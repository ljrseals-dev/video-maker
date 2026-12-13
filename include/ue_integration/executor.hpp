#pragma once
// Capability-aware C++17 render executor.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "renderer_interface.hpp"
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
namespace ue::integration {
struct TileConfig { std::uint32_t width=256, height=256; std::size_t worker_count=0; };
struct ExecutionResult { bool success=false; std::string error_message; std::size_t completed_tiles=0; };
inline ExecutionResult execute_render(RendererInterface& renderer, const SceneData& scene,
                                       Framebuffer& fb, const TileConfig& cfg = {}) {
    if (!cfg.width || !cfg.height) return {false,"Tile dimensions must be positive",0};
    if (!scene.vertices.valid() || !scene.indices.valid()) return {false,"Invalid scene buffer view",0};
    const auto cap = renderer.capability();
    if (cap == ExecutionCapability::Unsupported) return {false,"Renderer execution unsupported",0};
    if (cap == ExecutionCapability::Serial || cap == ExecutionCapability::InternalParallel) {
        try {
            auto view=fb.full_view();
            if (!view.valid()) return {false,"Invalid full framebuffer view",0};
            if (!renderer.render(scene,view)) return {false,std::string(renderer.name())+" returned failure",0};
            return {true,{},1};
        } catch (const std::exception& e) { return {false,e.what(),0}; }
          catch (...) { return {false,"Renderer threw a non-standard exception",0}; }
    }
    const std::size_t tx=(static_cast<std::size_t>(fb.width())-1)/cfg.width+1;
    const std::size_t ty=(static_cast<std::size_t>(fb.height())-1)/cfg.height+1;
    if (ty > static_cast<std::size_t>(-1)/tx) return {false,"Tile count overflow",0};
    const std::size_t total=tx*ty;
    const unsigned hw=std::thread::hardware_concurrency();
    const std::size_t requested=cfg.worker_count ? cfg.worker_count : std::min<std::size_t>(hw ? hw : 2u, 32u);
    const std::size_t workers=std::max<std::size_t>(1,std::min(requested,total));
    std::atomic<std::size_t> next{0}, completed{0};
    std::atomic<bool> cancelled{false};
    std::mutex error_mutex;
    std::string first_error;
    auto fail=[&](std::string message) {
        std::lock_guard<std::mutex> lock(error_mutex);
        if (first_error.empty()) first_error=std::move(message);
        cancelled.store(true,std::memory_order_release);
    };
    auto work=[&]() {
        while (!cancelled.load(std::memory_order_acquire)) {
            const auto index=next.fetch_add(1,std::memory_order_relaxed);
            if (index>=total) break;
            const auto x=(index%tx)*cfg.width, y=(index/tx)*cfg.height;
            const auto w=static_cast<std::uint32_t>(std::min<std::size_t>(cfg.width,fb.width()-x));
            const auto h=static_cast<std::uint32_t>(std::min<std::size_t>(cfg.height,fb.height()-y));
            try {
                auto view=fb.tile_view(static_cast<std::uint32_t>(x),static_cast<std::uint32_t>(y),w,h);
                if (!view.valid()) { fail("Executor constructed invalid tile view"); break; }
                if (!renderer.render(scene,view)) { fail("Tile render failed at index "+std::to_string(index)); break; }
                completed.fetch_add(1,std::memory_order_relaxed);
            } catch (const std::exception& e) { fail("Tile "+std::to_string(index)+": "+e.what()); break; }
              catch (...) { fail("Tile "+std::to_string(index)+" threw non-standard exception"); break; }
        }
    };
    std::vector<std::thread> threads;
    try {
        threads.reserve(workers);
        for (std::size_t i=0;i<workers;++i) threads.emplace_back(work);
    } catch (const std::exception& e) { fail(std::string("Worker creation failed: ")+e.what()); }
      catch (...) { fail("Worker creation failed: unknown exception"); }
    for (auto& thread:threads) if (thread.joinable()) thread.join();
    if (!first_error.empty()) return {false,first_error,completed.load()};
    if (completed.load()!=total) return {false,"Render cancelled before all tiles completed",completed.load()};
    return {true,{},completed.load()};
}
} // namespace ue::integration

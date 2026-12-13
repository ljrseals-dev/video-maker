#pragma once
// Unified renderer boundary; backend algorithms remain independent.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "framebuffer.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace ue::integration {
template<class T> struct BufferView {
    const T* data = nullptr;
    std::size_t size = 0;
    bool valid() const noexcept { return size == 0 || data != nullptr; }
};
struct Vertex {
    std::array<float,3> position{{0,0,0}};
    std::array<float,3> normal{{0,0,1}};
    std::array<float,2> uv{{0,0}};
};
enum class CoordinateSystem : std::uint8_t {
    Unspecified, RightHandedYUp, RightHandedZUp, LeftHandedYUp, LeftHandedZUp
};
struct SceneData {
    BufferView<Vertex> vertices{};
    BufferView<std::uint32_t> indices{};
    std::array<float,16> view_matrix{};
    std::array<float,16> projection_matrix{};
    CoordinateSystem coordinates = CoordinateSystem::Unspecified;
};
enum class ExecutionCapability : std::uint8_t { Serial, TileParallel, InternalParallel, Unsupported };
class RendererInterface {
public:
    virtual ~RendererInterface() = default;
    virtual const char* name() const noexcept = 0;
    // TileParallel promises concurrent calls on this same instance are safe,
    // with immutable shared scene data and disjoint writable target views.
    virtual ExecutionCapability capability() const noexcept = 0;
    virtual bool render(const SceneData& scene, FramebufferView& target) = 0;
};
} // namespace ue::integration

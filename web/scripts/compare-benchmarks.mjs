import{readFile}from"node:fs/promises";
const [rp,cp]=process.argv.slice(2);if(!rp||!cp){process.stderr.write("Usage: node scripts/compare-benchmarks.mjs native.json browser.json\n");process.exit(2);}
const r=JSON.parse(await readFile(rp,"utf8")),c=JSON.parse(await readFile(cp,"utf8"));
for(const [n,x]of[["reference",r],["candidate",c]])if(!x.metrics||!Number.isFinite(x.metrics.psnr_db)||!Number.isFinite(x.metrics.ssim_block_window)||!Number.isFinite(x.elapsed_ms)||!Number.isFinite(x.output_bytes))throw new Error(n+" record lacks required measurements.");
const ratio=(a,b)=>b===0?null:a/b;
process.stdout.write(JSON.stringify({reference:r.source||"reference",candidate:c.source||"candidate",psnr_delta_db:c.metrics.psnr_db-r.metrics.psnr_db,ssim_delta:c.metrics.ssim_block_window-r.metrics.ssim_block_window,elapsed_time_ratio_reference_over_candidate:ratio(r.elapsed_ms,c.elapsed_ms),output_size_ratio_reference_over_candidate:ratio(r.output_bytes,c.output_bytes),caveat:"Requires identical source frames, dimensions, color pipeline, frame count and controlled hardware/software."},null,2)+"\n");

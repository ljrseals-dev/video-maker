// Bounded exhaustive grid export. Does not call Brute Genius or run encoders.
export function enumerateParameterGrid(grid,maxCandidates=256){
 const keys=["width","height","fps","bitrate"];
 for(const k of keys)if(!Array.isArray(grid[k])||!grid[k].length)throw new TypeError("Grid "+k+" must be non-empty.");
 const count=keys.reduce((n,k)=>n*grid[k].length,1);
 if(!Number.isSafeInteger(count)||count>maxCandidates)throw new RangeError("Candidate count "+count+" exceeds ceiling "+maxCandidates+".");
 const out=[];
 for(const width of grid.width)for(const height of grid.height)for(const fps of grid.fps)for(const bitrate of grid.bitrate){
  if(![width,height,fps,bitrate].every(Number.isFinite)||width<=0||height<=0||fps<=0||bitrate<=0)throw new RangeError("Candidate values must be finite and positive.");
  out.push({id:"vp9-"+width+"x"+height+"-"+fps+"fps-"+bitrate+"bps",codec:"vp09.00.10.08",width,height,fps,bitrate});
 }
 return out;
}
export function attachMeasurement(candidate,measurement){
 if(!candidate||!measurement||!Number.isFinite(measurement.psnr_db)||!Number.isFinite(measurement.ssim)||!Number.isFinite(measurement.output_bytes))throw new TypeError("Require measured PSNR, SSIM and output size.");
 return {...candidate,measurement,measured:true};
}
if(import.meta.url==="file://"+process.argv[1]){
 const candidates=enumerateParameterGrid({width:[640,1280],height:[360,720],fps:[24,30],bitrate:[2000000,5000000]},64);
 process.stdout.write(JSON.stringify({schema_version:1,exhaustive:true,execution:"external-measurement-required",candidates},null,2)+"\n");
}

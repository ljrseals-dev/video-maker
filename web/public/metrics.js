// Full-reference metrics for matching RGBA8 frames.
// SSIM is a non-overlapping uniform-block variant, not canonical Gaussian-window SSIM.
export function compareRgba8(a,b,width,height,blockSize=8){
  if(!(a instanceof Uint8Array||a instanceof Uint8ClampedArray)||!(b instanceof Uint8Array||b instanceof Uint8ClampedArray))throw new TypeError("Frames must be byte arrays.");
  if(!Number.isInteger(width)||!Number.isInteger(height)||width<1||height<1||a.length!==width*height*4||b.length!==a.length)throw new RangeError("RGBA dimensions or buffers do not match.");
  if(!Number.isInteger(blockSize)||blockSize<1)throw new RangeError("Invalid block size.");
  const samples=width*height*3;let err=0;
  for(let p=0;p<width*height;p++)for(let c=0;c<3;c++){const d=a[p*4+c]-b[p*4+c];err+=d*d;}
  const mse=err/samples,psnrDb=mse===0?Infinity:10*Math.log10(65025/mse);
  const c1=(.01*255)**2,c2=(.03*255)**2;let sum=0,blocks=0;
  for(let y0=0;y0<height;y0+=blockSize)for(let x0=0;x0<width;x0+=blockSize){
    const av=[],bv=[];
    for(let y=y0;y<Math.min(height,y0+blockSize);y++)for(let x=x0;x<Math.min(width,x0+blockSize);x++){
      const i=(y*width+x)*4;
      av.push(.2126*a[i]+.7152*a[i+1]+.0722*a[i+2]);
      bv.push(.2126*b[i]+.7152*b[i+1]+.0722*b[i+2]);
    }
    const n=av.length,ma=av.reduce((s,v)=>s+v,0)/n,mb=bv.reduce((s,v)=>s+v,0)/n;
    let va=0,vb=0,cov=0;
    for(let i=0;i<n;i++){const da=av[i]-ma,db=bv[i]-mb;va+=da*da;vb+=db*db;cov+=da*db;}
    const d=n>1?n-1:1;va/=d;vb/=d;cov/=d;
    const den=(ma*ma+mb*mb+c1)*(va+vb+c2);
    sum+=den===0?1:((2*ma*mb+c1)*(2*cov+c2))/den;blocks++;
  }
  return {mse,psnrDb,ssim:blocks?sum/blocks:1,samples};
}
export function makeCandidateRecord(settings,aggregate,elapsedMs,outputBytes){
  if(!aggregate||!Number.isFinite(aggregate.mse)||!Number.isFinite(aggregate.ssim)||!Number.isInteger(aggregate.frames)||aggregate.frames<1||!Number.isFinite(elapsedMs)||!Number.isFinite(outputBytes))throw new TypeError("Incomplete candidate measurement.");
  return {schema_version:1,source:"video-maker procedural generator",encoder:"vp09.00.10.08",settings,
    metrics:{mse:aggregate.mse,psnr_db:aggregate.mse===0?Infinity:10*Math.log10(65025/aggregate.mse),ssim_block_window:aggregate.ssim,frames:aggregate.frames},
    elapsed_ms:elapsedMs,output_bytes:outputBytes,timestamp_policy:"round(frame_index * 1000000 / fps)",
    limitations:["SSIM is uniform block-window, not canonical Gaussian-window SSIM.","Audio is not encoded."]};
}

import createVideoMakerModule from "./video_maker.js";
let instance=null,ackResolver=null,cancelled=false;
self.onmessage=async({data:m})=>{
  if(m?.type==="ack"){if(ackResolver){const r=ackResolver;ackResolver=null;r();}return;}
  if(m?.type==="cancel"){cancelled=true;if(ackResolver){const r=ackResolver;ackResolver=null;r();}return;}
  if(m?.type!=="init")return;
  try{
    cancelled=false;instance=await createVideoMakerModule();
    const p=m.payload,rc=instance._vm_init(p.width,p.height,p.fps,p.duration);
    if(rc!==0)throw new Error("WASM renderer initialization failed (code "+rc+").");
    const total=instance._vm_total_frames(),bytes=instance._vm_frame_bytes();
    self.postMessage({type:"ready",total,width:instance._vm_frame_width(),height:instance._vm_frame_height(),bytes});
    for(let index=0;index<total&&!cancelled;index++){
      const ptr=instance._vm_render_next_frame();
      if(!ptr)throw new Error("Renderer stopped before declared frame count.");
      // Exactly one copy from WASM memory, then transfer ownership of that copy.
      const copy=new Uint8Array(bytes);copy.set(instance.HEAPU8.subarray(ptr,ptr+bytes));
      self.postMessage({type:"frame",index,buffer:copy.buffer},[copy.buffer]);
      // One frame maximum remains in flight until the UI acknowledges it.
      await new Promise(resolve=>{ackResolver=resolve;});
    }
    if(!cancelled)self.postMessage({type:"done"});
  }catch(e){self.postMessage({type:"error",message:e instanceof Error?e.message:String(e)});}
};

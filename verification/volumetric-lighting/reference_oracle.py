#!/usr/bin/env python3
"""Independent scalar-double oracle for ParallaxForge volumetric test scenes.

This deliberately does not import or call ParallaxForge code. It implements the
published scene equations in Python float64 and emits P6 references. The oracle
is deterministic and never writes into the repository's golden directory.
"""
from __future__ import annotations
import argparse
import math
from pathlib import Path

W, H = 160, 90
PI4 = 12.566370614359172

def clamp(x, lo=0.0, hi=1.0):
    return max(lo, min(hi, x))

def add(a,b): return (a[0]+b[0],a[1]+b[1],a[2]+b[2])
def sub(a,b): return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def mul(a,s): return (a[0]*s,a[1]*s,a[2]*s)
def dot(a,b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def length(a): return math.sqrt(dot(a,a))
def unit(a):
    n=length(a)
    return mul(a,1.0/n) if n>1e-12 and math.isfinite(n) else (0.0,0.0,0.0)

def srgb_to_linear(c):
    return tuple(v/12.92 if v<=0.04045 else ((v+0.055)/1.055)**2.4 for v in c)
def linear_to_srgb(c):
    return tuple(12.92*v if v<=0.0031308 else 1.055*max(0.0,v)**(1/2.4)-0.055 for v in c)
def quantize(c):
    return bytes(int(clamp(v)*255.0+0.5) for v in c)

def trunk_sdf(p, tx, tz):
    a=math.hypot(p[0]-tx,p[2]-tz)-0.18
    b=abs(p[1]-1.5)-1.5
    return math.hypot(max(a,0.0),max(b,0.0))+min(max(a,b),0.0)
def sphere_sdf(p,c,r):
    return length(sub(p,c))-r
TREE_CENTERS = tuple(
    (x, -2.0-z*2.2-offset)
    for z in range(6)
    for x, offset in ((-1.2,0.0),(1.2,0.0),(-2.0,.8),(2.0,.8))
)

def forest_sdf(p, blocker=False, near=False):
    # Every trunk has identical vertical extent and radius, so the minimum
    # capped-cylinder SDF is obtained from the nearest XZ center. This is
    # algebraically equivalent to taking min() over all 24 trunk SDFs.
    radial_sq = min((p[0]-x)*(p[0]-x)+(p[2]-z)*(p[2]-z)
                    for x,z in TREE_CENTERS)
    a=math.sqrt(radial_sq)-.18
    b=abs(p[1]-1.5)-1.5
    d=math.hypot(max(a,0.0),max(b,0.0))+min(max(a,b),0.0)
    if blocker: d=min(d,sphere_sdf(p,(0.0,1.5,-3.5),.72))
    if near: d=min(d,p[2]+.08)
    return d
def density(p):
    canopy=clamp((p[1]-1.0)/5.0)
    variation=.55+.45*math.sin(p[0]*2.7+p[2]*1.3)*math.sin(p[1]*3.1-p[2]*.7)
    return max(0.0,(.18+.62*canopy)*variation)

def phase(c,g):
    g=max(-.9,min(.9,g))
    d=max(1e-8,1+g*g-2*g*c)**1.5
    return (1-g*g)/(PI4*d)
def cone_weight(from_light, direction, inner, outer):
    axis=unit(direction)
    if length(axis)<1e-12: return 1.0
    c=dot(unit(from_light),axis)
    if c<=outer: return 0.0
    if inner<=outer: return 1.0
    t=clamp((c-outer)/(inner-outer))
    return t*t*(3.0-2.0*t)

def shadowed(p,to_light,distance,blocker):
    if distance<=.025: return False
    d=unit(to_light); t=.025
    for _ in range(40):
        if not t<distance-.025: break
        sd=forest_sdf(add(p,mul(d,t)),blocker=blocker)
        if not math.isfinite(sd) or sd<=.025: return True
        t+=max(.025,min(sd*.8,distance-t))
    return False

def integrate_world(ray, blocker=False, near=False):
    origin,direction=ray
    light_pos=(0.0,1.5,-7.0); light_dir=(0.0,0.0,1.0)
    trans=1.0; radiance=[0.0,0.0,0.0]
    start=.12; end=min(18.0,start+12.0); step=(end-start)/72.0
    for i in range(72):
        t=start+(i+.5)*step
        p=add(origin,mul(direction,t))
        sd=forest_sdf(p,blocker=blocker,near=near)
        if not math.isfinite(sd) or sd<=0.0: break
        to_light=sub(light_pos,p); ld=length(to_light)
        if ld<=1e-9 or ld>=12.0: continue
        cone=cone_weight(mul(to_light,-1.0),light_dir,.75,.35)
        if cone<=0.0 or shadowed(p,to_light,ld,blocker): continue
        den=density(p)
        if not math.isfinite(den) or den<=0.0: continue
        attenuation=1.0/(1.0+ld*ld)
        ph=phase(dot(mul(direction,-1.0),unit(to_light)),.3)
        trans_step=math.exp(-.18*den*step)
        amount=trans*1.2*den*step*90.0*attenuation*cone*ph
        radiance[0]+=amount
        radiance[1]+=.82*amount
        radiance[2]+=.58*amount
        trans*=trans_step
    return tuple(radiance)

def background_pixel(y):
    v=float(y)/H
    return (.035+.12*v,.055+.16*v,.10+.22*v)
def ray_for(x,y):
    dx=((x+.5)/W-.5)*.62
    dy=(.5-(y+.5)/H)*.36
    n=math.sqrt(dx*dx+dy*dy+1.0)
    return ((0.0,1.5,0.0),(dx/n,dy/n,-1.0/n))
def render_world(blocker=False,near=False):
    out=bytearray()
    for y in range(H):
        for x in range(W):
            base=background_pixel(y)
            if not near:
                u=(float(x)/W-.5)*12.0
                for tx in (-2.0,-1.2,1.2,2.0):
                    width=.07+.03*(1.0-float(y)/H)
                    if abs(u-tx)<width and y>H/5:
                        base=(.012,.025,.025)
            vol=integrate_world(ray_for(x,y),blocker=blocker,near=near)
            base=tuple(v/255.0 for v in quantize(base))
            linear=srgb_to_linear(base)
            out.extend(quantize(linear_to_srgb(add(linear,vol))))
    return ppm(out)

def depth_sample(x,y):
    # Bilinear interpolation, matching the normalized depth-field definition.
    xx=clamp(x)*(W-1); yy=clamp(y)*(H-1)
    x0=int(xx); y0=int(yy); x1=min(x0+1,W-1); y1=min(y0+1,H-1)
    tx=xx-x0; ty=yy-y0
    def at(a,b): return .18 if 68<=a<78 else .92
    a=at(x0,y0)*(1-tx)+at(x1,y0)*tx
    b=at(x0,y1)*(1-tx)+at(x1,y1)*tx
    return a*(1-ty)+b*ty
def integrate_fallback(u,v,pixel_depth):
    dx=.91-u; dy=.48-v
    distance=math.hypot(dx,dy)
    if distance<=1e-9 or distance>1.0: return (0.0,0.0,0.0)
    ds=1.0/72.0; trans=1.0; falloff=max(0.0,1.0-distance)
    out=[0.0,0.0,0.0]
    for i in range(72):
        t=(i+.5)*ds
        uu=u+dx*t; vv=v+dy*t
        ray_depth=pixel_depth+(.92-pixel_depth)*t
        if depth_sample(uu,vv)+.01<ray_depth: break
        den=(1.0-t)*falloff
        atten=math.exp(-.18*den*ds*32.0)
        amount=trans*den*1.2*ds*2.4*.35
        out[0]+=.7*amount; out[1]+=.82*amount; out[2]+=amount
        trans*=atten
    return tuple(out)
def render_fallback():
    out=bytearray()
    for y in range(H):
        for x in range(W):
            base=background_pixel(y)
            if 68<=x<78: base=(.012,.018,.025)
            u=(x+.5)/W; v=(y+.5)/H; z=depth_sample(u,v)
            base=tuple(v/255.0 for v in quantize(base))
            vol=integrate_fallback(u,v,z)
            out.extend(quantize(linear_to_srgb(add(srgb_to_linear(base),vol))))
    return ppm(out)

def ppm(pixels):
    return b"P6\n160 90\n255\n"+bytes(pixels)
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--output-dir",required=True,type=Path)
    args=ap.parse_args()
    args.output_dir.mkdir(parents=True,exist_ok=True)
    scenes={
      "flashlight-through-forest":render_world(),
      "screen-space-fallback":render_fallback(),
      "fully-occluded-light":render_world(blocker=True),
      "light-intersects-camera-near-plane":render_world(near=True),
    }
    for name,data in scenes.items():
        (args.output_dir/(name+".ppm")).write_bytes(data)
        print(f"REFERENCE_RENDER_PASS {name} bytes={len(data)}")
if __name__=="__main__":
    main()

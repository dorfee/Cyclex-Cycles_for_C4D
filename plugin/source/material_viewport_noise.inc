// SPDX-License-Identifier: GPL-3.0-or-later
// N8: CPU port of the pinned Cycles kernels used by Cyclex Noise/Voronoi, so node
// previews and the native viewport match IPR/Final for the same parameters.
// Sources (build/deps/cycles-source, commit a456b761034dda42c32eef9f4aae0fa5a5c9f604):
//   kernel/svm/noise.h, fractal_noise.h  (BSD-3-Clause, adapted from OSL; Sony Pictures
//     Imageworks Inc. et al., Blender Foundation)
//   kernel/svm/noisetex.h, voronoi.h, util/hash.h (Apache-2.0, Blender Foundation;
//     Jenkins lookup3 hash is public domain, PCG hash per Jarzynski & Olano)
// Only the paths Cyclex exposes: Noise 3D fBM (+distortion, normalize) and Voronoi
// 3D F1 Euclidean fractal (normalize off). See licenses/PROVENANCE.md.
namespace cyclesnoise
{
using u32=std::uint32_t;
using i32=std::int32_t;
struct F3 { float x=0,y=0,z=0; };
inline F3 Add(const F3& a,const F3& b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline F3 Mul(const F3& a,float s) { return {a.x*s,a.y*s,a.z*s}; }

inline u32 Rot(u32 x,int k) { return (x<<k)|(x>>(32-k)); }
inline void Final(u32& a,u32& b,u32& c)
{
	c^=b;c-=Rot(b,14);a^=c;a-=Rot(c,11);b^=a;b-=Rot(a,25);c^=b;c-=Rot(b,16);
	a^=c;a-=Rot(c,4);b^=a;b-=Rot(a,14);c^=b;c-=Rot(b,24);
}
inline u32 HashUint2(u32 kx,u32 ky)
{
	u32 a,b,c;a=b=c=0xdeadbeefu+(2u<<2)+13u;
	b+=ky;a+=kx;Final(a,b,c);return c;
}
inline u32 HashUint3(u32 kx,u32 ky,u32 kz)
{
	u32 a,b,c;a=b=c=0xdeadbeefu+(3u<<2)+13u;
	c+=kz;b+=ky;a+=kx;Final(a,b,c);return c;
}
inline u32 Bits(float f) { u32 u;std::memcpy(&u,&f,4);return u; }
inline float UintToFloatIncl(u32 n) { return float(n)*(1.0f/float(0xFFFFFFFFu)); }
inline float HashFloat2ToFloat(float x,float y) { return UintToFloatIncl(HashUint2(Bits(x),Bits(y))); }

inline float Fade(float t) { return t*t*t*(t*(t*6.0f-15.0f)+10.0f); }
inline float NegateIf(float v,int c) { return c?-v:v; }
inline float Grad3(int hash,float x,float y,float z)
{
	const int h=hash&15;
	const float u=h<8?x:y,vt=(h==12||h==14)?x:z,v=h<4?y:vt;
	return NegateIf(u,h&1)+NegateIf(v,h&2);
}
inline float FloorFrac(float x,int *i) { const float f=std::floor(x);*i=int(f);return x-f; }
inline float TriMix(float v0,float v1,float v2,float v3,float v4,float v5,float v6,float v7,float x,float y,float z)
{
	const float x1=1.0f-x,y1=1.0f-y,z1=1.0f-z;
	return z1*(y1*(v0*x1+v1*x)+y*(v2*x1+v3*x))+z*(y1*(v4*x1+v5*x)+y*(v6*x1+v7*x));
}
inline float Perlin3(float x,float y,float z)
{
	int X,Y,Z;
	const float fx=FloorFrac(x,&X),fy=FloorFrac(y,&Y),fz=FloorFrac(z,&Z);
	const float u=Fade(fx),v=Fade(fy),w=Fade(fz);
	auto h=[](int a,int b,int c){return int(HashUint3(u32(a),u32(b),u32(c)));};
	return TriMix(Grad3(h(X,Y,Z),fx,fy,fz),Grad3(h(X+1,Y,Z),fx-1,fy,fz),
		Grad3(h(X,Y+1,Z),fx,fy-1,fz),Grad3(h(X+1,Y+1,Z),fx-1,fy-1,fz),
		Grad3(h(X,Y,Z+1),fx,fy,fz-1),Grad3(h(X+1,Y,Z+1),fx-1,fy,fz-1),
		Grad3(h(X,Y+1,Z+1),fx,fy-1,fz-1),Grad3(h(X+1,Y+1,Z+1),fx-1,fy-1,fz-1),u,v,w);
}
inline float SNoise3(F3 p)
{
	// Same 100000 repeat and large-coordinate precision correction as Cycles.
	auto fix=[](float a){return std::fmod(a,100000.0f)+(std::fabs(a)>=1000000.0f?0.5f:0.0f);};
	p={fix(p.x),fix(p.y),fix(p.z)};
	return 0.9820f*Perlin3(p.x,p.y,p.z);
}
inline float Mix(float a,float b,float t) { return a+(b-a)*t; }
inline float NoiseFbm(const F3& p,float detail,float roughness,float lacunarity,bool normalize)
{
	float fscale=1,amp=1,maxamp=0,sum=0;
	for(int i=0;i<=int(detail);++i)
	{
		const float t=SNoise3(Mul(p,fscale));
		sum+=t*amp;maxamp+=amp;amp*=roughness;fscale*=lacunarity;
	}
	const float rmd=detail-std::floor(detail);
	if(rmd!=0.0f)
	{
		const float t=SNoise3(Mul(p,fscale)),sum2=sum+t*amp;
		return normalize?Mix(0.5f*sum/maxamp+0.5f,0.5f*sum2/(maxamp+amp)+0.5f,rmd):Mix(sum,sum2,rmd);
	}
	return normalize?0.5f*sum/maxamp+0.5f:sum;
}
inline F3 Offset(float seed)
{
	return {100.0f+HashFloat2ToFloat(seed,0.0f)*100.0f,100.0f+HashFloat2ToFloat(seed,1.0f)*100.0f,
		100.0f+HashFloat2ToFloat(seed,2.0f)*100.0f};
}
// svm_node_tex_noise, dimensions=3, type=fBM. output 0 = Fac, 1 = Color.
inline F3 NoiseTexture(F3 co,float scale,float detail,float roughness,float lacunarity,float distortion,bool normalize,bool color)
{
	detail=std::min(std::max(detail,0.0f),15.0f);roughness=std::max(roughness,0.0f);
	F3 p=Mul(co,scale);
	if(distortion!=0.0f)
		p=Add(p,{SNoise3(Add(p,Offset(0)))*distortion,SNoise3(Add(p,Offset(1)))*distortion,SNoise3(Add(p,Offset(2)))*distortion});
	const float value=NoiseFbm(p,detail,roughness,lacunarity,normalize);
	if(!color) return {value,value,value};
	return {value,NoiseFbm(Add(p,Offset(3)),detail,roughness,lacunarity,normalize),
		NoiseFbm(Add(p,Offset(4)),detail,roughness,lacunarity,normalize)};
}

// PCG 3D integer hash (util/hash.h hash_pcg3d_i / hash_int3_to_float3). Wrapping
// arithmetic is done in uint32 to keep the kernel's two's-complement result.
inline F3 HashInt3ToFloat3(i32 x,i32 y,i32 z)
{
	u32 vx=u32(x)*1664525u+1013904223u,vy=u32(y)*1664525u+1013904223u,vz=u32(z)*1664525u+1013904223u;
	vx+=vy*vz;vy+=vz*vx;vz+=vx*vy;
	vx^=u32(i32(vx)>>16);vy^=u32(i32(vy)>>16);vz^=u32(i32(vz)>>16);
	vx+=vy*vz;vy+=vz*vx;vz+=vx*vy;
	const float k=1.0f/float(0x7FFFFFFFu);
	return {float(i32(vx&0x7FFFFFFFu))*k,float(i32(vy&0x7FFFFFFFu))*k,float(i32(vz&0x7FFFFFFFu))*k};
}
struct VoronoiOut { float distance=0; F3 color; };
inline VoronoiOut VoronoiF1(const F3& coord,float randomness)
{
	const float cx=std::floor(coord.x),cy=std::floor(coord.y),cz=std::floor(coord.z);
	const F3 local{coord.x-cx,coord.y-cy,coord.z-cz};
	const i32 ix=i32(cx),iy=i32(cy),iz=i32(cz);
	float best=FLT_MAX;F3 target;i32 ox=0,oy=0,oz=0;
	for(int k=-1;k<=1;++k) for(int j=-1;j<=1;++j) for(int i=-1;i<=1;++i)
	{
		const F3 h=HashInt3ToFloat3(ix+i,iy+j,iz+k);
		const F3 point{float(i)+h.x*randomness,float(j)+h.y*randomness,float(k)+h.z*randomness};
		const float dx=point.x-local.x,dy=point.y-local.y,dz=point.z-local.z,d=dx*dx+dy*dy+dz*dz;
		if(d<best) {best=d;target=point;ox=i;oy=j;oz=k;}
	}
	VoronoiOut out;
	const float dx=target.x-local.x,dy=target.y-local.y,dz=target.z-local.z;
	out.distance=std::sqrt(dx*dx+dy*dy+dz*dz);
	out.color=HashInt3ToFloat3(ix+ox,iy+oy,iz+oz);
	return out;
}
// svm_node_tex_voronoi, dimensions=3, feature=F1, metric=Euclidean, normalize=false.
// output 0 = Distance, 1 = Color.
inline VoronoiOut VoronoiTexture(F3 co,float scale,float detail,float roughness,float lacunarity,float randomness)
{
	detail=std::min(std::max(detail,0.0f),15.0f);roughness=std::min(std::max(roughness,0.0f),1.0f);
	randomness=std::min(std::max(randomness,0.0f),1.0f);
	const F3 coord=Mul(co,scale);
	float amplitude=1,octaveScale=1;
	VoronoiOut out;
	const bool zero=detail==0.0f || roughness==0.0f;
	for(int i=0;i<=int(std::ceil(detail));++i)
	{
		const VoronoiOut octave=VoronoiF1(Mul(coord,octaveScale),randomness);
		if(zero) {out=octave;break;}
		if(float(i)<=detail)
		{
			out.distance+=octave.distance*amplitude;out.color=Add(out.color,Mul(octave.color,amplitude));
			octaveScale*=lacunarity;amplitude*=roughness;
		}
		else
		{
			const float rem=detail-std::floor(detail);
			if(rem!=0.0f)
			{
				out.distance=Mix(out.distance,out.distance+octave.distance*amplitude,rem);
				const F3 next=Add(out.color,Mul(octave.color,amplitude));
				out.color={Mix(out.color.x,next.x,rem),Mix(out.color.y,next.y,rem),Mix(out.color.z,next.z,rem)};
			}
		}
	}
	return out;
}
}

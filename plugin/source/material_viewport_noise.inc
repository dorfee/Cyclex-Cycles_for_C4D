// SPDX-License-Identifier: GPL-3.0-or-later
// N8: CPU port of the pinned Cycles procedural texture kernels, so node previews and the
// native viewport match IPR/Final for the same parameters.
// Sources (third_party/cycles, commit a456b761034dda42c32eef9f4aae0fa5a5c9f604):
//   kernel/svm/noise.h, fractal_noise.h  (BSD-3-Clause, adapted from OSL; Sony Pictures
//     Imageworks Inc. et al., Blender Foundation)
//   kernel/svm/noisetex.h, voronoi.h, checker.h, wave.h, magic.h, brick.h, white_noise.h,
//     gabor.h, util/hash.h (Apache-2.0, Blender Foundation; Voronoi smooth/edge after
//     Inigo Quilez, MIT; Jenkins lookup3 hash is public domain, PCG hash per Jarzynski &
//     Olano). See licenses/PROVENANCE.md.
// Scalar (non-SSE) kernel paths; one generic N-dimensional template replaces the
// per-dimension copies of the kernels, with the same hashes, loop orders and formulas.
namespace cyclesnoise
{
using u32=std::uint32_t;
using i32=std::int32_t;
struct F3 { float x=0,y=0,z=0; };
inline F3 Add(const F3& a,const F3& b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline F3 Mul(const F3& a,float s) { return {a.x*s,a.y*s,a.z*s}; }
inline float Mix(float a,float b,float t) { return a+(b-a)*t; }
inline float Clamp(float v,float lo,float hi) { return v<lo?lo:(v>hi?hi:v); }
constexpr float kPi=3.14159265358979323846f;

// N-dimensional float vector (N = 1..4); component order x, y, z, w.
template<int N> struct V
{
	float v[N]{};
	float& operator[](int i) { return v[i]; }
	float operator[](int i) const { return v[i]; }
};
template<int N> inline V<N> operator+(V<N> a,const V<N>& b) { for(int i=0;i<N;++i) a[i]+=b[i]; return a; }
template<int N> inline V<N> operator-(V<N> a,const V<N>& b) { for(int i=0;i<N;++i) a[i]-=b[i]; return a; }
template<int N> inline V<N> operator*(V<N> a,float s) { for(int i=0;i<N;++i) a[i]*=s; return a; }
template<int N> inline float Dot(const V<N>& a,const V<N>& b) { float s=0; for(int i=0;i<N;++i) s+=a[i]*b[i]; return s; }
template<int N> inline V<N> MixV(const V<N>& a,const V<N>& b,float t) { V<N> r; for(int i=0;i<N;++i) r[i]=Mix(a[i],b[i],t); return r; }
template<int N> inline V<N> FromF3(const F3& c,float w)
{
	V<N> r;
	if constexpr(N==1) r[0]=w;
	else {const float all[4]={c.x,c.y,c.z,w};for(int i=0;i<N;++i) r[i]=all[i];}
	return r;
}

// ---- util/hash.h ----
inline u32 Rot(u32 x,int k) { return (x<<k)|(x>>(32-k)); }
inline void Final(u32& a,u32& b,u32& c)
{
	c^=b;c-=Rot(b,14);a^=c;a-=Rot(c,11);b^=a;b-=Rot(a,25);c^=b;c-=Rot(b,16);
	a^=c;a-=Rot(c,4);b^=a;b-=Rot(a,14);c^=b;c-=Rot(b,24);
}
inline void MixHash(u32& a,u32& b,u32& c)
{
	a-=c;a^=Rot(c,4);c+=b;b-=a;b^=Rot(a,6);a+=c;c-=b;c^=Rot(b,8);b+=a;
	a-=c;a^=Rot(c,16);c+=b;b-=a;b^=Rot(a,19);a+=c;c-=b;c^=Rot(b,4);b+=a;
}
inline u32 HashUint(u32 kx) { u32 a,b,c;a=b=c=0xdeadbeefu+(1u<<2)+13u;a+=kx;Final(a,b,c);return c; }
inline u32 HashUint2(u32 kx,u32 ky) { u32 a,b,c;a=b=c=0xdeadbeefu+(2u<<2)+13u;b+=ky;a+=kx;Final(a,b,c);return c; }
inline u32 HashUint3(u32 kx,u32 ky,u32 kz) { u32 a,b,c;a=b=c=0xdeadbeefu+(3u<<2)+13u;c+=kz;b+=ky;a+=kx;Final(a,b,c);return c; }
inline u32 HashUint4(u32 kx,u32 ky,u32 kz,u32 kw)
{
	u32 a,b,c;a=b=c=0xdeadbeefu+(4u<<2)+13u;
	a+=kx;b+=ky;c+=kz;MixHash(a,b,c);a+=kw;Final(a,b,c);return c;
}
inline u32 Bits(float f) { u32 u;std::memcpy(&u,&f,4);return u; }
inline float UintToFloatIncl(u32 n) { return float(n)*(1.0f/float(0xFFFFFFFFu)); }
inline float HashF1(float x) { return UintToFloatIncl(HashUint(Bits(x))); }
inline float HashF2(float x,float y) { return UintToFloatIncl(HashUint2(Bits(x),Bits(y))); }
inline float HashF3(float x,float y,float z) { return UintToFloatIncl(HashUint3(Bits(x),Bits(y),Bits(z))); }
inline float HashF4(float x,float y,float z,float w) { return UintToFloatIncl(HashUint4(Bits(x),Bits(y),Bits(z),Bits(w))); }
inline float HashFloat2ToFloat(float x,float y) { return HashF2(x,y); }
// PCG 2D/3D/4D integer hashes. Wrapping arithmetic in uint32 keeps the kernel's
// two's-complement result; >> is the arithmetic shift of the signed kernel.
inline u32 Sar16(u32 v) { return u32(i32(v)>>16); }
inline void Pcg2(i32 x,i32 y,float out[2])
{
	u32 vx=u32(x)*1664525u+1013904223u,vy=u32(y)*1664525u+1013904223u;
	vx+=vy*1664525u;vy+=vx*1664525u;vx^=Sar16(vx);vy^=Sar16(vy);vx+=vy*1664525u;vy+=vx*1664525u;
	const float k=1.0f/float(0x7FFFFFFFu);
	out[0]=float(i32(vx&0x7FFFFFFFu))*k;out[1]=float(i32(vy&0x7FFFFFFFu))*k;
}
inline void Pcg3(i32 x,i32 y,i32 z,float out[3])
{
	u32 vx=u32(x)*1664525u+1013904223u,vy=u32(y)*1664525u+1013904223u,vz=u32(z)*1664525u+1013904223u;
	vx+=vy*vz;vy+=vz*vx;vz+=vx*vy;vx^=Sar16(vx);vy^=Sar16(vy);vz^=Sar16(vz);vx+=vy*vz;vy+=vz*vx;vz+=vx*vy;
	const float k=1.0f/float(0x7FFFFFFFu);
	out[0]=float(i32(vx&0x7FFFFFFFu))*k;out[1]=float(i32(vy&0x7FFFFFFFu))*k;out[2]=float(i32(vz&0x7FFFFFFFu))*k;
}
inline void Pcg4(i32 x,i32 y,i32 z,i32 w,float out[4])
{
	u32 vx=u32(x)*1664525u+1013904223u,vy=u32(y)*1664525u+1013904223u,vz=u32(z)*1664525u+1013904223u,vw=u32(w)*1664525u+1013904223u;
	vx+=vy*vw;vy+=vz*vx;vz+=vx*vy;vw+=vy*vz;
	vx^=Sar16(vx);vy^=Sar16(vy);vz^=Sar16(vz);vw^=Sar16(vw);
	vx+=vy*vw;vy+=vz*vx;vz+=vx*vy;vw+=vy*vz;
	const float k=1.0f/float(0x7FFFFFFFu);
	out[0]=float(i32(vx&0x7FFFFFFFu))*k;out[1]=float(i32(vy&0x7FFFFFFFu))*k;out[2]=float(i32(vz&0x7FFFFFFFu))*k;out[3]=float(i32(vw&0x7FFFFFFFu))*k;
}
inline F3 HashInt3ToFloat3(i32 x,i32 y,i32 z) { float h[3];Pcg3(x,y,z,h);return {h[0],h[1],h[2]}; }
// hash_intN_to_floatN (cell points) and hash_intN_to_float3 (cell colors) for N = 2..4.
template<int N> inline V<N> HashCell(const i32 c[N])
{
	V<N> r;float h[4]{};
	if constexpr(N==2) Pcg2(c[0],c[1],h); else if constexpr(N==3) Pcg3(c[0],c[1],c[2],h); else Pcg4(c[0],c[1],c[2],c[3],h);
	for(int i=0;i<N;++i) r[i]=h[i];
	return r;
}
template<int N> inline F3 HashCellColor(const i32 c[N])
{
	float h[4]{};
	if constexpr(N==2) Pcg3(c[0],c[1],0,h); else if constexpr(N==3) Pcg3(c[0],c[1],c[2],h); else Pcg4(c[0],c[1],c[2],c[3],h);
	return {h[0],h[1],h[2]};
}
// hash_float_to_float3 for 1D cells.
inline F3 HashFloatToFloat3(float k) { return {HashF1(k),HashF2(k,1.0f),HashF2(k,2.0f)}; }

// ---- noise.h: Perlin 1D..4D ----
inline float Fade(float t) { return t*t*t*(t*(t*6.0f-15.0f)+10.0f); }
inline float NegateIf(float v,int c) { return c?-v:v; }
inline float FloorFrac(float x,int *i) { const float f=std::floor(x);*i=int(f);return x-f; }
inline float Grad1(int hash,float x) { const int h=hash&15;const float g=float(1+(h&7));return NegateIf(g,h&8)*x; }
inline float Grad2(int hash,float x,float y)
{
	const int h=hash&7;const float u=h<4?x:y,v=2.0f*(h<4?y:x);
	return NegateIf(u,h&1)+NegateIf(v,h&2);
}
inline float Grad3(int hash,float x,float y,float z)
{
	const int h=hash&15;
	const float u=h<8?x:y,vt=(h==12||h==14)?x:z,v=h<4?y:vt;
	return NegateIf(u,h&1)+NegateIf(v,h&2);
}
inline float Grad4(int hash,float x,float y,float z,float w)
{
	const int h=hash&31;const float u=h<24?x:y,v=h<16?y:z,s=h<8?z:w;
	return NegateIf(u,h&1)+NegateIf(v,h&2)+NegateIf(s,h&4);
}
inline float BiMix(float v0,float v1,float v2,float v3,float x,float y)
{
	const float x1=1.0f-x;return (1.0f-y)*(v0*x1+v1*x)+y*(v2*x1+v3*x);
}
inline float TriMix(float v0,float v1,float v2,float v3,float v4,float v5,float v6,float v7,float x,float y,float z)
{
	const float x1=1.0f-x,y1=1.0f-y,z1=1.0f-z;
	return z1*(y1*(v0*x1+v1*x)+y*(v2*x1+v3*x))+z*(y1*(v4*x1+v5*x)+y*(v6*x1+v7*x));
}
inline float Perlin1(float x)
{
	int X;const float fx=FloorFrac(x,&X),u=Fade(fx);
	return Mix(Grad1(int(HashUint(u32(X))),fx),Grad1(int(HashUint(u32(X+1))),fx-1.0f),u);
}
inline float Perlin2(float x,float y)
{
	int X,Y;const float fx=FloorFrac(x,&X),fy=FloorFrac(y,&Y),u=Fade(fx),v=Fade(fy);
	auto h=[](int a,int b){return int(HashUint2(u32(a),u32(b)));};
	return BiMix(Grad2(h(X,Y),fx,fy),Grad2(h(X+1,Y),fx-1,fy),Grad2(h(X,Y+1),fx,fy-1),Grad2(h(X+1,Y+1),fx-1,fy-1),u,v);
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
inline float Perlin4(float x,float y,float z,float w)
{
	int X,Y,Z,W;
	const float fx=FloorFrac(x,&X),fy=FloorFrac(y,&Y),fz=FloorFrac(z,&Z),fw=FloorFrac(w,&W);
	const float u=Fade(fx),v=Fade(fy),t=Fade(fz),s=Fade(fw);
	auto h=[](int a,int b,int c,int d){return int(HashUint4(u32(a),u32(b),u32(c),u32(d)));};
	auto layer=[&](int dw,float gw){
		return TriMix(Grad4(h(X,Y,Z,W+dw),fx,fy,fz,gw),Grad4(h(X+1,Y,Z,W+dw),fx-1,fy,fz,gw),
			Grad4(h(X,Y+1,Z,W+dw),fx,fy-1,fz,gw),Grad4(h(X+1,Y+1,Z,W+dw),fx-1,fy-1,fz,gw),
			Grad4(h(X,Y,Z+1,W+dw),fx,fy,fz-1,gw),Grad4(h(X+1,Y,Z+1,W+dw),fx-1,fy,fz-1,gw),
			Grad4(h(X,Y+1,Z+1,W+dw),fx,fy-1,fz-1,gw),Grad4(h(X+1,Y+1,Z+1,W+dw),fx-1,fy-1,fz-1,gw),u,v,t);};
	return Mix(layer(0,fw),layer(1,fw-1.0f),s);
}
// snoise_Nd: same 100000 repeat and large-coordinate precision correction as Cycles.
template<int N> inline float SNoise(V<N> p)
{
	for(int i=0;i<N;++i) p[i]=std::fmod(p[i],100000.0f)+(std::fabs(p[i])>=1000000.0f?0.5f:0.0f);
	if constexpr(N==1) return 0.2500f*Perlin1(p[0]);
	else if constexpr(N==2) return 0.6616f*Perlin2(p[0],p[1]);
	else if constexpr(N==3) return 0.9820f*Perlin3(p[0],p[1],p[2]);
	else return 0.8344f*Perlin4(p[0],p[1],p[2],p[3]);
}
inline float SNoise3(F3 p) { V<3> v;v[0]=p.x;v[1]=p.y;v[2]=p.z;return SNoise<3>(v); }

// ---- fractal_noise.h ----
template<int N> inline float NoiseFbm(const V<N>& p,float detail,float roughness,float lacunarity,bool normalize)
{
	float fscale=1,amp=1,maxamp=0,sum=0;
	for(int i=0;i<=int(detail);++i)
	{
		const float t=SNoise<N>(p*fscale);
		sum+=t*amp;maxamp+=amp;amp*=roughness;fscale*=lacunarity;
	}
	const float rmd=detail-std::floor(detail);
	if(rmd!=0.0f)
	{
		const float t=SNoise<N>(p*fscale),sum2=sum+t*amp;
		return normalize?Mix(0.5f*sum/maxamp+0.5f,0.5f*sum2/(maxamp+amp)+0.5f,rmd):Mix(sum,sum2,rmd);
	}
	return normalize?0.5f*sum/maxamp+0.5f:sum;
}
inline float NoiseFbm(const F3& p,float detail,float roughness,float lacunarity,bool normalize)
{
	V<3> v;v[0]=p.x;v[1]=p.y;v[2]=p.z;return NoiseFbm<3>(v,detail,roughness,lacunarity,normalize);
}
template<int N> inline float NoiseMultiFractal(V<N> p,float detail,float roughness,float lacunarity)
{
	float value=1,pwr=1;
	for(int i=0;i<=int(detail);++i) {value*=(pwr*SNoise<N>(p)+1.0f);pwr*=roughness;p=p*lacunarity;}
	const float rmd=detail-std::floor(detail);
	if(rmd!=0.0f) value*=(rmd*pwr*SNoise<N>(p)+1.0f);
	return value;
}
template<int N> inline float NoiseHeteroTerrain(V<N> p,float detail,float roughness,float lacunarity,float offset)
{
	float pwr=roughness,value=offset+SNoise<N>(p);
	p=p*lacunarity;
	for(int i=1;i<=int(detail);++i) {value+=(SNoise<N>(p)+offset)*pwr*value;pwr*=roughness;p=p*lacunarity;}
	const float rmd=detail-std::floor(detail);
	if(rmd!=0.0f) value+=rmd*((SNoise<N>(p)+offset)*pwr*value);
	return value;
}
template<int N> inline float NoiseHybridMultiFractal(V<N> p,float detail,float roughness,float lacunarity,float offset,float gain)
{
	float pwr=1,value=0,weight=1;
	for(int i=0;weight>0.001f && i<=int(detail);++i)
	{
		weight=std::fmin(weight,1.0f);
		const float signal=(SNoise<N>(p)+offset)*pwr;
		pwr*=roughness;value+=weight*signal;weight*=gain*signal;p=p*lacunarity;
	}
	const float rmd=detail-std::floor(detail);
	if(rmd!=0.0f && weight>0.001f) {weight=std::fmin(weight,1.0f);value+=rmd*weight*((SNoise<N>(p)+offset)*pwr);}
	return value;
}
template<int N> inline float NoiseRidgedMultiFractal(V<N> p,float detail,float roughness,float lacunarity,float offset,float gain)
{
	float pwr=roughness,signal=offset-std::fabs(SNoise<N>(p));
	signal*=signal;
	float value=signal,weight=1;
	for(int i=1;i<=int(detail);++i)
	{
		p=p*lacunarity;weight=Clamp(signal*gain,0.0f,1.0f);
		signal=offset-std::fabs(SNoise<N>(p));signal*=signal;signal*=weight;value+=signal*pwr;pwr*=roughness;
	}
	return value;
}
// Wire noise type order: 0 fBM, 1 Multifractal, 2 Hybrid, 3 Ridged, 4 Hetero Terrain.
template<int N> inline float NoiseSelect(const V<N>& p,float detail,float roughness,float lacunarity,float offset,float gain,int type,bool normalize)
{
	switch(type)
	{
		case 1:return NoiseMultiFractal<N>(p,detail,roughness,lacunarity);
		case 2:return NoiseHybridMultiFractal<N>(p,detail,roughness,lacunarity,offset,gain);
		case 3:return NoiseRidgedMultiFractal<N>(p,detail,roughness,lacunarity,offset,gain);
		case 4:return NoiseHeteroTerrain<N>(p,detail,roughness,lacunarity,offset);
		default:return NoiseFbm<N>(p,detail,roughness,lacunarity,normalize);
	}
}
// random_floatN_offset: 1D uses the one-argument hash, 2D..4D the (seed, axis) hash.
template<int N> inline V<N> RandomOffset(float seed)
{
	V<N> r;
	if constexpr(N==1) r[0]=100.0f+HashF1(seed)*100.0f;
	else for(int i=0;i<N;++i) r[i]=100.0f+HashF2(seed,float(i))*100.0f;
	return r;
}
template<int N> inline F3 NoiseTextureN(const V<N>& co,float detail,float roughness,float lacunarity,float offset,float gain,
	float distortion,int type,bool normalize,bool color)
{
	V<N> p=co;
	if(distortion!=0.0f)
	{
		V<N> d;
		for(int i=0;i<N;++i) d[i]=SNoise<N>(p+RandomOffset<N>(float(i)))*distortion;
		p=p+d;
	}
	const float value=NoiseSelect<N>(p,detail,roughness,lacunarity,offset,gain,type,normalize);
	if(!color) return {value,value,value};
	// Color seeds follow the distortion seeds: N and N+1 (1D: 1 and 2).
	const float s=float(N==1?1:N);
	return {value,NoiseSelect<N>(p+RandomOffset<N>(s),detail,roughness,lacunarity,offset,gain,type,normalize),
		NoiseSelect<N>(p+RandomOffset<N>(s+1.0f),detail,roughness,lacunarity,offset,gain,type,normalize)};
}
struct NoiseParams { int dimensions=3,type=0; float w=0,scale=5,detail=2,roughness=.5f,lacunarity=2,offset=0,gain=1,distortion=0; bool normalize=true; };
// svm_node_tex_noise. Returns Fac in x (color false) or the Color (color true).
inline F3 NoiseTexture(F3 co,const NoiseParams& n,bool color)
{
	const float detail=Clamp(n.detail,0.0f,15.0f),roughness=std::fmax(n.roughness,0.0f);
	co=Mul(co,n.scale);const float w=n.w*n.scale;
	switch(n.dimensions)
	{
		case 1:return NoiseTextureN<1>(FromF3<1>(co,w),detail,roughness,n.lacunarity,n.offset,n.gain,n.distortion,n.type,n.normalize,color);
		case 2:return NoiseTextureN<2>(FromF3<2>(co,w),detail,roughness,n.lacunarity,n.offset,n.gain,n.distortion,n.type,n.normalize,color);
		case 4:return NoiseTextureN<4>(FromF3<4>(co,w),detail,roughness,n.lacunarity,n.offset,n.gain,n.distortion,n.type,n.normalize,color);
		default:return NoiseTextureN<3>(FromF3<3>(co,w),detail,roughness,n.lacunarity,n.offset,n.gain,n.distortion,n.type,n.normalize,color);
	}
}
// Legacy entry (3D fBM), kept for callers outside the node evaluator.
inline F3 NoiseTexture(F3 co,float scale,float detail,float roughness,float lacunarity,float distortion,bool normalize,bool color)
{
	NoiseParams n;n.scale=scale;n.detail=detail;n.roughness=roughness;n.lacunarity=lacunarity;n.distortion=distortion;n.normalize=normalize;
	return NoiseTexture(co,n,color);
}

// ---- voronoi.h ----
// Wire orders: feature 0 F1, 1 F2, 2 Smooth F1, 3 Distance to Edge, 4 N-Sphere Radius;
// metric 0 Euclidean, 1 Manhattan, 2 Chebychev, 3 Minkowski.
struct VoronoiParams { float scale=5,detail=0,roughness=.5f,lacunarity=2,smoothness=1,exponent=.5f,randomness=1,maxDistance=0; bool normalize=false; int feature=0,metric=0; };
struct VoronoiOut { float distance=0; F3 color; float position[4]{}; float radius=0; };
template<int N> inline float VDistance(const V<N>& a,const V<N>& b,const VoronoiParams& p)
{
	float s=0;
	switch(p.metric)
	{
		case 1: for(int i=0;i<N;++i) s+=std::fabs(a[i]-b[i]); return s;
		case 2: for(int i=0;i<N;++i) s=std::fmax(s,std::fabs(a[i]-b[i])); return s;
		case 3: for(int i=0;i<N;++i) s+=std::pow(std::fabs(a[i]-b[i]),p.exponent); return std::pow(s,1.0f/p.exponent);
		default: for(int i=0;i<N;++i) s+=(a[i]-b[i])*(a[i]-b[i]); return std::sqrt(s);
	}
}
template<int N> inline float VDistanceBound(const V<N>& a,const V<N>& b,const VoronoiParams& p)
{
	if(p.metric==0) {float s=0;for(int i=0;i<N;++i) s+=(a[i]-b[i])*(a[i]-b[i]);return s;}
	if(p.metric==3) {float s=0;for(int i=0;i<N;++i) s+=std::pow(std::fabs(a[i]-b[i]),p.exponent);return s;}
	return VDistance<N>(a,b,p);
}
// voronoi_position: 1D -> (0,0,0,w), 2D -> (x,y,0,0), 3D -> (x,y,z,0), 4D -> (x,y,z,w).
template<int N> inline void SetPosition(float out[4],const V<N>& p)
{
	for(int i=0;i<4;++i) out[i]=0;
	if constexpr(N==1) out[3]=p[0];
	else for(int i=0;i<N;++i) out[i]=p[i];
}
// Iterates the (2r+1)^N neighbor offsets with the first axis fastest, as the kernel loops.
template<int N,class F> inline void ForCells(int r,F&& f)
{
	i32 o[4]{};
	for(int i=0;i<N;++i) o[i]=-r;
	for(;;)
	{
		f(o);
		int axis=0;
		while(axis<N && ++o[axis]>r) {o[axis]=-r;++axis;}
		if(axis==N) return;
	}
}
template<int N> struct Cell
{
	V<N> local; i32 cell[4]{};
	explicit Cell(const V<N>& coord) { for(int i=0;i<N;++i) {const float f=std::floor(coord[i]);cell[i]=i32(f);local[i]=coord[i]-f;} }
	V<N> Point(const i32 o[4],float randomness) const
	{
		i32 c[4]{};for(int i=0;i<N;++i) c[i]=cell[i]+o[i];
		V<N> h=HashCell<N>(c),r;for(int i=0;i<N;++i) r[i]=float(o[i])+h[i]*randomness;
		return r;
	}
	F3 Color(const i32 o[4]) const { i32 c[4]{};for(int i=0;i<N;++i) c[i]=cell[i]+o[i];return HashCellColor<N>(c); }
	V<N> Base() const { V<N> r;for(int i=0;i<N;++i) r[i]=float(cell[i]);return r; }
};
template<int N> inline VoronoiOut VoronoiF1(const VoronoiParams& p,const V<N>& coord)
{
	const Cell<N> c(coord);
	float best=FLT_MAX;i32 target[4]{};V<N> position;
	ForCells<N>(1,[&](const i32 o[4]){
		const V<N> point=c.Point(o,p.randomness);const float d=VDistanceBound<N>(point,c.local,p);
		if(d<best) {best=d;for(int i=0;i<4;++i) target[i]=o[i];position=point;}});
	VoronoiOut out;out.distance=VDistance<N>(position,c.local,p);out.color=c.Color(target);
	SetPosition<N>(out.position,position+c.Base());
	return out;
}
template<int N> inline VoronoiOut VoronoiSmoothF1(const VoronoiParams& p,const V<N>& coord)
{
	const Cell<N> c(coord);
	float distance=0,h=-1;F3 color;V<N> position;
	ForCells<N>(2,[&](const i32 o[4]){
		const V<N> point=c.Point(o,p.randomness);const float d=VDistance<N>(point,c.local,p);
		if(h==-1.0f) h=1.0f;
		else {const float x=0.5f+0.5f*(distance-d)/p.smoothness;h=x<0?0:(x>=1?1:(3.0f-2.0f*x)*(x*x));}
		float correction=p.smoothness*h*(1.0f-h);
		distance=Mix(distance,d,h)-correction;
		correction/=1.0f+3.0f*p.smoothness;
		const F3 cellColor=c.Color(o);
		color={Mix(color.x,cellColor.x,h)-correction,Mix(color.y,cellColor.y,h)-correction,Mix(color.z,cellColor.z,h)-correction};
		V<N> mixed=MixV<N>(position,point,h);for(int i=0;i<N;++i) mixed[i]-=correction;position=mixed;});
	VoronoiOut out;out.distance=distance;out.color=color;SetPosition<N>(out.position,c.Base()+position);
	return out;
}
template<int N> inline VoronoiOut VoronoiF2(const VoronoiParams& p,const V<N>& coord)
{
	const Cell<N> c(coord);
	float d1=FLT_MAX,d2=FLT_MAX;i32 o1[4]{},o2[4]{};V<N> p1,p2;
	ForCells<N>(1,[&](const i32 o[4]){
		const V<N> point=c.Point(o,p.randomness);const float d=VDistance<N>(point,c.local,p);
		if(d<d1) {d2=d1;d1=d;for(int i=0;i<4;++i) {o2[i]=o1[i];o1[i]=o[i];}p2=p1;p1=point;}
		else if(d<d2) {d2=d;for(int i=0;i<4;++i) o2[i]=o[i];p2=point;}});
	VoronoiOut out;out.distance=d2;out.color=c.Color(o2);SetPosition<N>(out.position,p2+c.Base());
	return out;
}
template<int N> inline float VoronoiDistanceToEdge(const VoronoiParams& p,const V<N>& coord)
{
	const Cell<N> c(coord);
	V<N> closest;float best=FLT_MAX;
	ForCells<N>(1,[&](const i32 o[4]){
		const V<N> toPoint=c.Point(o,p.randomness)-c.local;const float d=Dot<N>(toPoint,toPoint);
		if(d<best) {best=d;closest=toPoint;}});
	best=FLT_MAX;
	ForCells<N>(1,[&](const i32 o[4]){
		const V<N> toPoint=c.Point(o,p.randomness)-c.local,perpendicular=toPoint-closest;
		const float l2=Dot<N>(perpendicular,perpendicular);
		if(l2>0.0001f) {const float d=Dot<N>((closest+toPoint)*0.5f,perpendicular*(1.0f/std::sqrt(l2)));best=std::fmin(best,d);}});
	return best;
}
template<int N> inline float VoronoiNSphereRadius(const VoronoiParams& p,const V<N>& coord)
{
	const Cell<N> c(coord);
	V<N> closest;i32 closestOffset[4]{};float best=FLT_MAX;
	ForCells<N>(1,[&](const i32 o[4]){
		const V<N> point=c.Point(o,p.randomness),d=point-c.local;const float l2=Dot<N>(d,d);
		if(l2<best) {best=l2;closest=point;for(int i=0;i<4;++i) closestOffset[i]=o[i];}});
	best=FLT_MAX;V<N> second;
	ForCells<N>(1,[&](const i32 o[4]){
		bool center=true;for(int i=0;i<N;++i) center=center&&o[i]==0;
		if(center) return;
		i32 shifted[4]{};for(int i=0;i<N;++i) shifted[i]=o[i]+closestOffset[i];
		const V<N> point=c.Point(shifted,p.randomness),d=closest-point;const float l2=Dot<N>(d,d);
		if(l2<best) {best=l2;second=point;}});
	const V<N> d=second-closest;
	return std::sqrt(Dot<N>(d,d))/2.0f;
}
// 1D specializations (scalar hash of the cell coordinate, |a-b| distance for every metric).
inline float V1Point(float cell,float offset,float randomness) { return offset+HashF1(cell+offset)*randomness; }
template<> inline VoronoiOut VoronoiF1<1>(const VoronoiParams& p,const V<1>& coord)
{
	const float cell=std::floor(coord[0]),local=coord[0]-cell;
	float best=FLT_MAX,targetOffset=0,target=0;
	for(int i=-1;i<=1;++i) {const float point=V1Point(cell,float(i),p.randomness),d=std::fabs(point-local);if(d<best) {targetOffset=float(i);best=d;target=point;}}
	VoronoiOut out;out.distance=best;out.color=HashFloatToFloat3(cell+targetOffset);out.position[3]=target+cell;
	return out;
}
template<> inline VoronoiOut VoronoiSmoothF1<1>(const VoronoiParams& p,const V<1>& coord)
{
	const float cell=std::floor(coord[0]),local=coord[0]-cell;
	float distance=0,position=0,h=-1;F3 color;
	for(int i=-2;i<=2;++i)
	{
		const float point=V1Point(cell,float(i),p.randomness),d=std::fabs(point-local);
		if(h==-1.0f) h=1.0f;
		else {const float x=0.5f+0.5f*(distance-d)/p.smoothness;h=x<0?0:(x>=1?1:(3.0f-2.0f*x)*(x*x));}
		float correction=p.smoothness*h*(1.0f-h);
		distance=Mix(distance,d,h)-correction;correction/=1.0f+3.0f*p.smoothness;
		const F3 cellColor=HashFloatToFloat3(cell+float(i));
		color={Mix(color.x,cellColor.x,h)-correction,Mix(color.y,cellColor.y,h)-correction,Mix(color.z,cellColor.z,h)-correction};
		position=Mix(position,point,h)-correction;
	}
	VoronoiOut out;out.distance=distance;out.color=color;out.position[3]=cell+position;
	return out;
}
template<> inline VoronoiOut VoronoiF2<1>(const VoronoiParams& p,const V<1>& coord)
{
	const float cell=std::floor(coord[0]),local=coord[0]-cell;
	float d1=FLT_MAX,d2=FLT_MAX,o1=0,o2=0,p1=0,p2=0;
	for(int i=-1;i<=1;++i)
	{
		const float point=V1Point(cell,float(i),p.randomness),d=std::fabs(point-local);
		if(d<d1) {d2=d1;d1=d;o2=o1;o1=float(i);p2=p1;p1=point;}
		else if(d<d2) {d2=d;o2=float(i);p2=point;}
	}
	VoronoiOut out;out.distance=d2;out.color=HashFloatToFloat3(cell+o2);out.position[3]=p2+cell;
	return out;
}
template<> inline float VoronoiDistanceToEdge<1>(const VoronoiParams& p,const V<1>& coord)
{
	const float cell=std::floor(coord[0]),local=coord[0]-cell;
	const float mid=HashF1(cell)*p.randomness,left=-1.0f+HashF1(cell-1.0f)*p.randomness,right=1.0f+HashF1(cell+1.0f)*p.randomness;
	return std::fmin(std::fabs((mid+left)/2.0f-local),std::fabs((mid+right)/2.0f-local));
}
template<> inline float VoronoiNSphereRadius<1>(const VoronoiParams& p,const V<1>& coord)
{
	const float cell=std::floor(coord[0]),local=coord[0]-cell;
	float closest=0,closestOffset=0,best=FLT_MAX;
	for(int i=-1;i<=1;++i) {const float point=V1Point(cell,float(i),p.randomness),d=std::fabs(point-local);if(d<best) {best=d;closest=point;closestOffset=float(i);}}
	best=FLT_MAX;float second=0;
	for(int i=-1;i<=1;++i)
	{
		if(i==0) continue;
		const float offset=float(i)+closestOffset,point=V1Point(cell,offset,p.randomness),d=std::fabs(closest-point);
		if(d<best) {best=d;second=point;}
	}
	return std::fabs(second-closest)/2.0f;
}
template<int N> inline VoronoiOut FractalVoronoi(const VoronoiParams& p,const V<N>& coord)
{
	float amplitude=1,maxAmplitude=0,scale=1;
	VoronoiOut out;
	const bool zero=p.detail==0.0f || p.roughness==0.0f;
	for(int i=0;i<=int(std::ceil(p.detail));++i)
	{
		const V<N> scaled=coord*scale;
		const VoronoiOut octave=p.feature==1?VoronoiF2<N>(p,scaled):(p.feature==2 && p.smoothness!=0.0f?VoronoiSmoothF1<N>(p,scaled):VoronoiF1<N>(p,scaled));
		if(zero) {maxAmplitude=1;out=octave;break;}
		if(float(i)<=p.detail)
		{
			maxAmplitude+=amplitude;out.distance+=octave.distance*amplitude;out.color=Add(out.color,Mul(octave.color,amplitude));
			for(int k=0;k<4;++k) out.position[k]=Mix(out.position[k],octave.position[k]/scale,amplitude);
			scale*=p.lacunarity;amplitude*=p.roughness;
		}
		else
		{
			const float rem=p.detail-std::floor(p.detail);
			if(rem!=0.0f)
			{
				maxAmplitude=Mix(maxAmplitude,maxAmplitude+amplitude,rem);
				out.distance=Mix(out.distance,out.distance+octave.distance*amplitude,rem);
				const F3 next=Add(out.color,Mul(octave.color,amplitude));
				out.color={Mix(out.color.x,next.x,rem),Mix(out.color.y,next.y,rem),Mix(out.color.z,next.z,rem)};
				for(int k=0;k<4;++k) out.position[k]=Mix(out.position[k],Mix(out.position[k],octave.position[k]/scale,amplitude),rem);
			}
		}
	}
	if(p.normalize) {out.distance/=maxAmplitude*p.maxDistance;out.color=Mul(out.color,1.0f/maxAmplitude);}
	for(int k=0;k<4;++k) out.position[k]=p.scale!=0.0f?out.position[k]/p.scale:0.0f;
	return out;
}
template<int N> inline float FractalDistanceToEdge(const VoronoiParams& p,const V<N>& coord)
{
	float amplitude=1,maxAmplitude=p.maxDistance,scale=1,distance=8;
	const bool zero=p.detail==0.0f || p.roughness==0.0f;
	for(int i=0;i<=int(std::ceil(p.detail));++i)
	{
		const float octave=VoronoiDistanceToEdge<N>(p,coord*scale);
		if(zero) {distance=octave;break;}
		if(float(i)<=p.detail)
		{
			maxAmplitude=Mix(maxAmplitude,p.maxDistance/scale,amplitude);
			distance=Mix(distance,std::fmin(distance,octave/scale),amplitude);
			scale*=p.lacunarity;amplitude*=p.roughness;
		}
		else
		{
			const float rem=p.detail-std::floor(p.detail);
			if(rem!=0.0f)
			{
				const float lerpAmplitude=Mix(maxAmplitude,p.maxDistance/scale,amplitude);
				maxAmplitude=Mix(maxAmplitude,lerpAmplitude,rem);
				const float lerpDistance=Mix(distance,std::fmin(distance,octave/scale),amplitude);
				distance=Mix(distance,std::fmin(distance,lerpDistance),rem);
			}
		}
	}
	if(p.normalize) distance/=maxAmplitude;
	return distance;
}
template<int N> inline VoronoiOut VoronoiDispatch(VoronoiParams p,const V<N>& coord)
{
	VoronoiOut out;
	const float r=0.5f+0.5f*p.randomness;
	if(p.feature==3) {p.maxDistance=r;out.distance=FractalDistanceToEdge<N>(p,coord);return out;}
	if(p.feature==4) {out.radius=VoronoiNSphereRadius<N>(p,coord);return out;}
	if constexpr(N==1) p.maxDistance=r;
	else {V<N> zero,corner;for(int i=0;i<N;++i) corner[i]=r;p.maxDistance=VDistance<N>(zero,corner,p);}
	if(p.feature==1) p.maxDistance*=2.0f;
	return FractalVoronoi<N>(p,coord);
}
// svm_node_tex_voronoi. Outputs: distance, color, position xyz + w, radius.
inline VoronoiOut VoronoiTexture(F3 co,float w,int dimensions,VoronoiParams p)
{
	p.detail=Clamp(p.detail,0.0f,15.0f);p.roughness=Clamp(p.roughness,0.0f,1.0f);
	p.randomness=Clamp(p.randomness,0.0f,1.0f);p.smoothness=Clamp(p.smoothness/2.0f,0.0f,0.5f);
	co=Mul(co,p.scale);w*=p.scale;
	switch(dimensions)
	{
		case 1:return VoronoiDispatch<1>(p,FromF3<1>(co,w));
		case 2:return VoronoiDispatch<2>(p,FromF3<2>(co,w));
		case 4:return VoronoiDispatch<4>(p,FromF3<4>(co,w));
		default:return VoronoiDispatch<3>(p,FromF3<3>(co,w));
	}
}
// Legacy entry (3D F1 Euclidean, normalize off).
inline VoronoiOut VoronoiTexture(F3 co,float scale,float detail,float roughness,float lacunarity,float randomness)
{
	VoronoiParams p;p.scale=scale;p.detail=detail;p.roughness=roughness;p.lacunarity=lacunarity;p.randomness=randomness;
	return VoronoiTexture(co,0.0f,3,p);
}

// ---- checker.h ----
inline float Checker(F3 p)
{
	p.x=(p.x+0.000001f)*0.999999f;p.y=(p.y+0.000001f)*0.999999f;p.z=(p.z+0.000001f)*0.999999f;
	auto cell=[](float v){const int i=int(std::floor(v));return i<0?-i:i;};
	const int xi=cell(p.x),yi=cell(p.y),zi=cell(p.z);
	return ((xi%2==yi%2)==(zi%2))?1.0f:0.0f;
}

// ---- wave.h ---- (type 0 bands / 1 rings; direction and profile in wire order)
inline float Wave(int type,int bands,int rings,int profile,F3 p,float distortion,float detail,float dscale,float droughness,float phase)
{
	p={(p.x+0.000001f)*0.999999f,(p.y+0.000001f)*0.999999f,(p.z+0.000001f)*0.999999f};
	float n;
	if(type==0) n=bands==0?p.x*20.0f:(bands==1?p.y*20.0f:(bands==2?p.z*20.0f:(p.x+p.y+p.z)*10.0f));
	else
	{
		F3 rp=p;
		if(rings==0) rp.x=0; else if(rings==1) rp.y=0; else if(rings==2) rp.z=0;
		n=std::sqrt(rp.x*rp.x+rp.y*rp.y+rp.z*rp.z)*20.0f;
	}
	n+=phase;
	if(distortion!=0.0f) n+=distortion*(NoiseFbm(Mul(p,dscale),detail,droughness,2.0f,true)*2.0f-1.0f);
	if(profile==0) return 0.5f+0.5f*std::sin(n-kPi*0.5f);
	n/=2.0f*kPi;
	if(profile==1) return n-std::floor(n);
	return std::fabs(n-std::floor(n+0.5f))*2.0f;
}

// ---- magic.h ----
inline F3 Magic(const F3& p,float scale,int n,float distortion)
{
	const float twoPi=2.0f*kPi;
	const float px=std::fmod(p.x*scale,twoPi),py=std::fmod(p.y*scale,twoPi),pz=std::fmod(p.z*scale,twoPi);
	float x=std::sin((px+py+pz)*5.0f),y=std::cos((-px+py-pz)*5.0f),z=-std::cos((-px-py+pz)*5.0f);
	if(n>0)
	{
		x*=distortion;y*=distortion;z*=distortion;y=-std::cos(x-y+z);y*=distortion;
		if(n>1) {x=std::cos(x-y-z);x*=distortion;
		if(n>2) {z=std::sin(-x-y-z);z*=distortion;
		if(n>3) {x=-std::cos(-x+y-z);x*=distortion;
		if(n>4) {y=-std::sin(-x+y+z);y*=distortion;
		if(n>5) {y=-std::cos(-x+y+z);y*=distortion;
		if(n>6) {x=std::cos(x+y+z);x*=distortion;
		if(n>7) {z=std::sin(x+y-z);z*=distortion;
		if(n>8) {x=-std::cos(-x-y+z);x*=distortion;
		if(n>9) {y=-std::sin(x-y+z);y*=distortion;}}}}}}}}}
	}
	if(distortion!=0.0f) {distortion*=2.0f;x/=distortion;y/=distortion;z/=distortion;}
	return {0.5f-x,0.5f-y,0.5f-z};
}

// ---- brick.h ---- Returns tint (x) and mortar factor (y).
inline float BrickNoise(u32 n)
{
	n=(n+1013u)&0x7fffffffu;n=(n>>13)^n;
	const u32 nn=(n*(n*n*60493u+19990303u)+1376312589u)&0x7fffffffu;
	return 0.5f*(float(nn)/1073741824.0f);
}
inline F3 Brick(const F3& p,float mortarSize,float mortarSmooth,float bias,float brickWidth,float rowHeight,
	float offsetAmount,int offsetFrequency,float squashAmount,int squashFrequency)
{
	float offset=0;
	const int row=int(std::floor(p.y/rowHeight));
	if(offsetFrequency && squashFrequency)
	{
		brickWidth*=(row%squashFrequency)?1.0f:squashAmount;
		offset=(row%offsetFrequency)?0.0f:(brickWidth*offsetAmount);
	}
	const int brick=int(std::floor((p.x+offset)/brickWidth));
	const float x=(p.x+offset)-brickWidth*float(brick),y=p.y-rowHeight*float(row);
	const float tint=Clamp(BrickNoise(u32(row)*65536u+u32(brick&0xFFFF))+bias,0.0f,1.0f);
	float minDist=std::fmin(std::fmin(x,y),std::fmin(brickWidth-x,rowHeight-y)),mortar;
	if(minDist>=mortarSize) mortar=0;
	else if(mortarSmooth==0.0f) mortar=1;
	else
	{
		minDist=1.0f-minDist/mortarSize;
		const float f=minDist/mortarSmooth;
		mortar=f<=0?0:(f>=1?1:3.0f*f*f-2.0f*f*f*f);
	}
	return {tint,mortar,0};
}

// ---- white_noise.h ----
inline float WhiteNoiseValue(int dimensions,const F3& v,float w)
{
	switch(dimensions)
	{
		case 1:return HashF1(w);
		case 2:return HashF2(v.x,v.y);
		case 4:return HashF4(v.x,v.y,v.z,w);
		default:return HashF3(v.x,v.y,v.z);
	}
}
inline F3 WhiteNoiseColor(int dimensions,const F3& v,float w)
{
	switch(dimensions)
	{
		case 1:return HashFloatToFloat3(w);
		case 2:return {HashF2(v.x,v.y),HashF3(v.x,v.y,1.0f),HashF3(v.x,v.y,2.0f)};
		case 4:return {HashF4(v.x,v.y,v.z,w),HashF4(v.z,v.x,w,v.y),HashF4(w,v.z,v.y,v.x)};
		default:return {HashF3(v.x,v.y,v.z),HashF4(v.x,v.y,v.z,1.0f),HashF4(v.x,v.y,v.z,2.0f)};
	}
}

// ---- gabor.h ---- Returns value (x), phase (y), intensity (z).
constexpr int kImpulses=8;
inline void GaborKernel2(float px,float py,float frequency,float orientation,float& re,float& im)
{
	const float d2=px*px+py*py;
	const float envelope=std::exp(-kPi*d2)*(0.5f+0.5f*std::cos(kPi*d2));
	const float angle=2.0f*kPi*(px*frequency*std::cos(orientation)+py*frequency*std::sin(orientation));
	re=envelope*std::cos(angle);im=envelope*std::sin(angle);
}
inline void Gabor2(float cx,float cy,float frequency,float isotropy,float base,float& sumRe,float& sumIm)
{
	const float fx=std::floor(cx),fy=std::floor(cy),lx=cx-fx,ly=cy-fy;
	for(int j=-1;j<=1;++j) for(int i=-1;i<=1;++i)
	{
		const float cellX=fx+float(i),cellY=fy+float(j),px=lx-float(i),py=ly-float(j);
		for(int k=0;k<kImpulses;++k)
		{
			const float orientation=base+(HashF3(cellX,cellY,float(k*3))-0.5f)*kPi*isotropy;
			const float s=float(k*3+1);
			const float centerX=HashF3(cellX,cellY,s),centerY=HashF3(s,cellX,cellY);
			const float kx=px-centerX,ky=py-centerY;
			if(kx*kx+ky*ky>=1.0f) continue;
			const float weight=HashF3(cellX,cellY,float(k*3+2))<0.5f?-1.0f:1.0f;
			float re=0,im=0;GaborKernel2(kx,ky,frequency,orientation,re,im);
			sumRe+=weight*re;sumIm+=weight*im;
		}
	}
}
inline void Gabor3(const F3& c,float frequency,float isotropy,const F3& base,float& sumRe,float& sumIm)
{
	const float fx=std::floor(c.x),fy=std::floor(c.y),fz=std::floor(c.z);
	const float lx=c.x-fx,ly=c.y-fy,lz=c.z-fz;
	for(int kk=-1;kk<=1;++kk) for(int j=-1;j<=1;++j) for(int i=-1;i<=1;++i)
	{
		const float cx=fx+float(i),cy=fy+float(j),cz=fz+float(kk),px=lx-float(i),py=ly-float(j),pz=lz-float(kk);
		for(int k=0;k<kImpulses;++k)
		{
			F3 orientation=base;
			if(isotropy!=0.0f)
			{
				// compute_3d_orientation: spherical randomization, hash_float4_to_float2(seed) * pi.
				const float s=float(k*3);
				float inclination=std::acos(base.z);
				float azimuth=(base.y<0.0f?-1.0f:1.0f)*std::acos(base.x/std::sqrt(base.x*base.x+base.y*base.y));
				inclination+=HashF4(cx,cy,cz,s)*kPi*isotropy;
				azimuth+=HashF4(cz,cx,s,cy)*kPi*isotropy;
				orientation={std::sin(inclination)*std::cos(azimuth),std::sin(inclination)*std::sin(azimuth),std::cos(inclination)};
			}
			const float s=float(k*3+1);
			// hash_float4_to_float3(cell, s): (x,y,z,w), (z,x,w,y), (w,z,y,x).
			const float centerX=HashF4(cx,cy,cz,s),centerY=HashF4(cz,cx,s,cy),centerZ=HashF4(s,cz,cy,cx);
			const float kx=px-centerX,ky=py-centerY,kz=pz-centerZ,d2=kx*kx+ky*ky+kz*kz;
			if(d2>=1.0f) continue;
			const float weight=HashF4(cx,cy,cz,float(k*3+2))<0.5f?-1.0f:1.0f;
			const float envelope=std::exp(-kPi*d2)*(0.5f+0.5f*std::cos(kPi*d2));
			const float angle=2.0f*kPi*frequency*(kx*orientation.x+ky*orientation.y+kz*orientation.z);
			sumRe+=weight*envelope*std::cos(angle);sumIm+=weight*envelope*std::sin(angle);
		}
	}
}
inline F3 Gabor(const F3& coordinates,float scale,float frequency,float anisotropy,float orientation2d,F3 orientation3d,int type)
{
	const F3 c=Mul(coordinates,scale);
	const float isotropy=1.0f-Clamp(anisotropy,0.0f,1.0f);
	frequency=std::fmax(0.001f,frequency);
	float re=0,im=0,deviation;
	if(type==0)
	{
		Gabor2(c.x,c.y,frequency,isotropy,orientation2d,re,im);
		deviation=std::sqrt(float(kImpulses)*0.5f*0.25f);
	}
	else
	{
		const float l=std::sqrt(orientation3d.x*orientation3d.x+orientation3d.y*orientation3d.y+orientation3d.z*orientation3d.z);
		orientation3d=l>0?Mul(orientation3d,1.0f/l):F3{0,0,0};
		Gabor3(c,frequency,isotropy,orientation3d,re,im);
		deviation=std::sqrt(float(kImpulses)*0.5f*(1.0f/(4.0f*1.41421356237f)));
	}
	const float normalization=6.0f*deviation;
	return {(im/normalization)*0.5f+0.5f,(std::atan2(im,re)+kPi)/(2.0f*kPi),std::sqrt(re*re+im*im)/normalization};
}
}

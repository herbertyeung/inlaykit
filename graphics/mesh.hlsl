// Linear blend skinning. Each joint contains three rows of an affine transform.
cbuffer Pose : register(b0,space1) {
    float4 bones[6];
    float4 camera; // scale, sin(yaw), cos(yaw), grid width
    float4 offset; // translation and opacity
    float4 tint;
};
struct Input {
    float3 position : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float weight : TEXCOORD2;
    float4 color : TEXCOORD3;
};
struct Pixel {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
};
float3 joint(float4 p, int i) {
    return float3(dot(bones[i],p),dot(bones[i+1],p),dot(bones[i+2],p));
}
Pixel vs(Input input, uint instance : SV_InstanceID) {
    float4 p=float4(input.position,1);
    float3 v=lerp(joint(p,0),joint(p,3),input.weight);
    float3 rotated=float3(v.x*camera.z+v.z*camera.y,v.y,v.z*camera.z-v.x*camera.y);
    uint n=(uint)camera.w;
    float2 cell=(float2(instance%n,instance/n)+.5)*2/n-1;
    Pixel output;
    output.position=float4((rotated.xy*camera.x+offset.xy)/n+cell, .5+rotated.z*.45+offset.z,1);
    output.uv=input.uv;
    output.color=input.color*tint*float4(1,1,1,offset.w);
    return output;
}
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
Texture2D atlas : register(t0,space2);
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
SamplerState texSampler : register(s0,space2);
float4 ps(Pixel input) : SV_Target {
    float4 value=atlas.Sample(texSampler,input.uv)*input.color;
    return float4(value.rgb*value.a,value.a);
}

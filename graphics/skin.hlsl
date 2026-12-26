cbuffer Palette : register(b0,space1) { float4 rows[768]; };
struct Input {
    float3 position : TEXCOORD0;
    float2 uv : TEXCOORD1;
    uint4 joints : TEXCOORD2;
    float4 weights : TEXCOORD3;
    float4 tint : TEXCOORD4;
};
struct Pixel {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 tint : TEXCOORD1;
};
Pixel vs(Input input) {
    float4 p=float4(input.position,1);
    float3 skinned=0;
    [unroll] for(int k=0;k<4;k++) {
        uint i=3*input.joints[k];
        skinned+=input.weights[k]*float3(dot(rows[i],p),dot(rows[i+1],p),dot(rows[i+2],p));
    }
    Pixel output;
    output.position=float4(skinned,1);
    output.uv=input.uv;
    output.tint=input.tint;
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
    float4 c=atlas.Sample(texSampler,input.uv)*input.tint;
    return float4(c.rgb*c.a,c.a);
}

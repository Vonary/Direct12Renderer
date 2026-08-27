#include "vertexData.hlsli"

cbuffer Tranformation : register(b0)
{
    matrix mvp;
    float reserved[48];
}

VertexOut main(VertexIn In)
{   
    VertexOut Out;
    Out.posH = mul(float4(In.pos, 1.0f), mvp);
    Out.color = float4(In.pos + float3(0.5f, 0.5f, 0.5f), 1.0f);
    return Out;
}
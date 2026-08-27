#include "vertexData.hlsli"


float4 main(VertexOut psIn) : SV_Target
{
    return psIn.color;
}
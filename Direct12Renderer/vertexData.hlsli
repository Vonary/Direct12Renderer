struct VertexIn
{
    float3 pos : Position;
    float4 color : Color;
};
    
struct VertexOut
{
    float4 posH : SV_Position;
    float4 color : Color;
};
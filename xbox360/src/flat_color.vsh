struct VS_INPUT
{
    float4 position : POSITION0;
    float4 color : COLOR0;
};

struct VS_OUTPUT
{
    float4 position : POSITION0;
    float4 color : COLOR0;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    output.position = input.position;
    output.color = input.color;
    return output;
}

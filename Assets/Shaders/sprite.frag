#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 FragColor;

uniform sampler2D uTexture;
uniform vec4 uColor;
uniform int uCircleMask;   // 1 = circular Shadow Fight 2 portrait medallion
uniform vec4 uBorderColor; // Bronze/crimson ring around circular portraits

void main()
{
    vec4 texColor = texture(uTexture, vTexCoord) * uColor;

    if (uCircleMask == 1)
    {
        vec2 centered = vTexCoord - vec2(0.5);
        float dist = length(centered);

        if (dist > 0.50)
        {
            discard;
        }
        if (dist > 0.44)
        {
            FragColor = uBorderColor;
            return;
        }
    }

    FragColor = texColor;
}
#version 300 es
precision highp float;
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uTexture;
uniform vec3 uBodyColor;

void main()
{
    vec4 tex = texture(uTexture, vUV);
    // Discard transparent pixels OR white/light-gray screenshot backgrounds
    if (tex.a < 0.15 || (tex.r > 0.65 && tex.g > 0.65 && tex.b > 0.65))
        discard;
    FragColor = vec4(uBodyColor, 1.0);
}
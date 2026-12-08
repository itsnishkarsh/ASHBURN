#version 300 es
precision highp float;

in vec3 vColor;
in vec3 vNormal;
in vec2 vTexCoord;
in vec3 vFragPos;

out vec4 FragColor;

uniform vec3 uBodyColor;     // Pure pitch-black (#020203)
uniform vec3 uRimColor;      // Unused for pure SF2 silhouette (kept for compatibility)
uniform vec3 uEmissiveColor; // Pure glow for slash arcs & sparks
uniform float uEmissiveMix;  // 0.0 = pure ink-black silhouette, 1.0 = glowing VFX
uniform vec3 uViewPos;

void main()
{
    vec3 finalColor = mix(uBodyColor, uEmissiveColor, uEmissiveMix);
    FragColor = vec4(finalColor, 1.0);
}
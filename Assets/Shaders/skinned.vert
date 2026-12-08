#version 300 es
precision highp float;

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in ivec4 aBoneIDs;
layout (location = 3) in vec4 aWeights;

out vec3 vColor;
out vec3 vNormal;
out vec2 vTexCoord;
out vec3 vFragPos;

const int MAX_BONES = 128;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat4 uBoneMatrices[MAX_BONES];

void main()
{
    mat4 skinMatrix =
        uBoneMatrices[aBoneIDs.x] * aWeights.x +
        uBoneMatrices[aBoneIDs.y] * aWeights.y +
        uBoneMatrices[aBoneIDs.z] * aWeights.z +
        uBoneMatrices[aBoneIDs.w] * aWeights.w;

    vec4 localPos = skinMatrix * vec4(aPos, 1.0);
    vec4 worldPos = uModel * localPos;

    vFragPos = worldPos.xyz;
    vNormal = mat3(transpose(inverse(uModel * skinMatrix))) * aNormal;
    vColor = vec3(1.0);
    vTexCoord = vec2(0.0);

    gl_Position = uProjection * uView * worldPos;
}
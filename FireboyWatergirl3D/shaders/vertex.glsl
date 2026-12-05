#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

uniform vec2 uvScale;    // texture repeat count (big floor -> repeat many times)
uniform vec2 uvOffset;   // texture scroll (flowing lava / water)

out vec3 FragPos;    // world-space position (for lighting)
out vec3 Normal;     // world-space normal
out vec2 TexCoord;

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    // normal matrix: keeps normals correct even when model has scale
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoord = aTexCoord * uvScale + uvOffset;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}

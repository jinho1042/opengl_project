#version 330 core

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform vec3 objectColor;   // object color
uniform vec3 lightPos;      // light position
uniform vec3 lightColor;    // light color
uniform vec3 viewPos;       // camera position (for specular)

out vec4 FragColor;

void main()
{
    // 1. ambient: faces not hit by light are not fully black
    float ambientStrength = 0.25;
    vec3 ambient = ambientStrength * lightColor;

    // 2. diffuse: brighter when facing the light
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;

    // 3. specular: shiny highlight
    float specularStrength = 0.4;
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular = specularStrength * spec * lightColor;

    vec3 result = (ambient + diffuse + specular) * objectColor;
    FragColor = vec4(result, 1.0);
}

#version 330 core

#define MAX_POINT_LIGHTS 8

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform vec3 objectColor;   // object color (multiplied with texture)
uniform sampler2D tex;      // texture
uniform int useTexture;     // 1 = use texture, 0 = color only
uniform float emissive;     // 0 = normal, 1 = glows by itself (lava)

// main light
uniform vec3 lightPos;
uniform vec3 lightColor;
uniform vec3 viewPos;       // camera position (for specular)

// extra point lights (red glow around lava etc.)
uniform int numPointLights;
uniform vec3 pointLightPos[MAX_POINT_LIGHTS];
uniform vec3 pointLightColor[MAX_POINT_LIGHTS];

out vec4 FragColor;

void main()
{
    vec4 texel = vec4(1.0);
    if (useTexture == 1)
        texel = texture(tex, TexCoord);
    vec3 baseColor = objectColor * texel.rgb;

    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    // ---- main light: Phong (ambient + diffuse + specular) ----
    vec3 ambient = 0.25 * lightColor;

    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;

    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular = 0.3 * spec * lightColor;

    vec3 light = ambient + diffuse + specular;

    // ---- point lights: diffuse only, fades with distance ----
    for (int i = 0; i < numPointLights; i++) {
        vec3 toLight = pointLightPos[i] - FragPos;
        float dist = length(toLight);
        float attenuation = 1.0 / (1.0 + 0.22 * dist + 0.20 * dist * dist);
        float d = max(dot(norm, normalize(toLight)), 0.0);
        light += d * attenuation * pointLightColor[i];
    }

    vec3 litColor = light * baseColor;

    // emissive surfaces (lava) stay bright even without light
    vec3 result = mix(litColor, baseColor * 1.15, emissive);
    FragColor = vec4(result, texel.a);   // png transparency (used by title / game over screens)
}

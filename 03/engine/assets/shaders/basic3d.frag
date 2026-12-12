#version 450 core

in vec3 v_Normal;
in vec2 v_TexCoord;
in vec3 v_WorldPosition;

uniform vec3 u_LightDirection;
uniform vec4 u_Color;
uniform sampler2D u_Albedo;

out vec4 color;

void main() {
    vec3 normal = normalize(v_Normal);
    vec3 light = normalize(-u_LightDirection);
    float diffuse = max(dot(normal, light), 0.0);
    float ambient = 0.22;

    vec4 albedo = texture(u_Albedo, v_TexCoord) * u_Color;
    vec3 lit = albedo.rgb * (ambient + diffuse * 0.85);
    color = vec4(lit, albedo.a);
}

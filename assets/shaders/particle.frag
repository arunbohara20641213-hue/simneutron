#version 460 core
in vec3 vWorldPos;

uniform vec3 cameraPos;
uniform vec3 color;

out vec4 fragColor;

void main()
{
    // Circular point: discard corners outside the unit circle in point space
    if (length(gl_PointCoord - vec2(0.5)) > 0.5) {
        discard;
    }

    // Fade based on distance from camera
    float dist = length(vWorldPos - cameraPos);
    float alpha = smoothstep(100.0, 0.0, dist);

    fragColor = vec4(color * alpha, alpha);
}
#version 460 core
in vec2 vTexCoord;

uniform sampler2D sceneTexture;      // Original HDR scene or blur source
uniform sampler2D bloomTexture;      // Blurred bloom result (used in composite mode)
uniform int mode;       // 0: extract bright, 1: horizontal blur, 2: vertical blur, 3: composite
uniform float threshold;
uniform float intensity;
uniform vec2 pixelSize; // 1.0 / screenSize

out vec4 fragColor;

void main()
{
    if (mode == 0) {
        // Extract bright pixels above threshold
        vec3 color = texture(sceneTexture, vTexCoord).rgb;
        float brightness = max(max(color.r, color.g), color.b);
        float bright = smoothstep(threshold, threshold + 0.1, brightness);
        fragColor = vec4(color * bright, 1.0);
    }
    else if (mode == 1) {
        // Horizontal Gaussian blur
        vec3 color = vec3(0.0);
        float totalWeight = 0.0;
        float weights[9] = float[9](
            0.0162, 0.0545, 0.1248, 0.2032, 0.2418, 0.2032, 0.1248, 0.0545, 0.0162
        );
        float offsets[9] = float[9](
            -4.0, -3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0, 4.0
        );
        for (int i = 0; i < 9; ++i) {
            color += texture(sceneTexture, vTexCoord + vec2(offsets[i] * pixelSize.x, 0.0)).rgb * weights[i];
            totalWeight += weights[i];
        }
        fragColor = vec4(color / totalWeight, 1.0);
    }
    else if (mode == 2) {
        // Vertical Gaussian blur
        vec3 color = vec3(0.0);
        float totalWeight = 0.0;
        float weights[9] = float[9](
            0.0162, 0.0545, 0.1248, 0.2032, 0.2418, 0.2032, 0.1248, 0.0545, 0.0162
        );
        float offsets[9] = float[9](
            -4.0, -3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0, 4.0
        );
        for (int i = 0; i < 9; ++i) {
            color += texture(sceneTexture, vTexCoord + vec2(0.0, offsets[i] * pixelSize.y)).rgb * weights[i];
            totalWeight += weights[i];
        }
        fragColor = vec4(color / totalWeight, 1.0);
    }
    else if (mode == 3) {
        // Composite: original + bloom + tonemapping (Reinhard)
        vec3 original = texture(sceneTexture, vTexCoord).rgb;
        vec3 bloom = texture(bloomTexture, vTexCoord).rgb;

        // Combine: original + bloom * intensity
        vec3 combined = original + bloom * intensity;

        // Reinhard tonemapping: color / (1 + color)
        vec3 tonemapped = combined / (1.0 + combined);

        // Simple gamma correction
        tonemapped = pow(tonemapped, vec3(1.0 / 2.2));

        fragColor = vec4(tonemapped, 1.0);
    }
    else {
        fragColor = texture(sceneTexture, vTexCoord);
    }
}
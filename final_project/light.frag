#version 410

uniform sampler2D color;
uniform sampler2D gbuff_normal;
uniform sampler2D position;
uniform sampler2D shadowMap;

layout (std140) uniform LightMatrices
{
    mat4 lightView;
    mat4 lightOrtho;
};

uniform vec3 lightDir;

uniform samplerCube skybox;
uniform mat4 invViewProj;
uniform vec3 cameraPos;

smooth in vec2 uvCoords;

out vec4 fragColor;

void main()
{
	// Fetch values saved by geo.frag
	vec3 worldPos  = texture(position, uvCoords).xyz;
	vec3 norm     = normalize(texture(gbuff_normal, uvCoords).xyz);
	vec3 albedo   = texture(color, uvCoords).xyz;

	// Use skybox if there is no geometry
	if (texture(position, uvCoords).w == 0.0) {
		vec4 farPoint = invViewProj * vec4(uvCoords * 2.0 - 1.0, 1.0, 1.0);
		vec3 viewDir = normalize(farPoint.xyz / farPoint.w - cameraPos);

		// blurred sky color at the horizon
		vec3 haze = textureLod(skybox, normalize(vec3(viewDir.x, 0.03, viewDir.z)), 7.0).rgb;
		vec3 sky = texture(skybox, viewDir).rgb;

		// fade from haze into the sky
		float t = smoothstep(0.0, 0.1, viewDir.y);
		fragColor = vec4(mix(haze, sky, t), 1.0);
		return;
	}

	// Lambertian lighting
	float lambda = dot(normalize(norm), normalize(-lightDir));
	lambda = clamp(lambda, 0.0, 1.0);

	vec3 diffuse = lambda * albedo;

	// Apply shadows
	vec4 shadowSpace = lightOrtho * lightView * vec4(worldPos, 1.0);

	vec3 shadowUV_Depth = shadowSpace.xyz * 0.5 + 0.5;
	float thisDepth = shadowUV_Depth.z;

	// Slope-scaled bias: grows as the sun hits the surface at a shallower angle
	float facing = clamp(dot(norm, normalize(-lightDir)), 0.05, 1.0);
	float slope = sqrt(1.0 - facing * facing) / facing;
	float bias = clamp(0.0003 * slope, 0.0001, 0.0008);

	// PCF: test a 3x3 grid of neighboring shadow-map texels and average, for soft edges
	vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
	float shadow = 0.0;
	for (int x = -1; x <= 1; x++) {
		for (int y = -1; y <= 1; y++) {
			float shadowMapDepth = texture(shadowMap, shadowUV_Depth.xy + vec2(x, y) * texel).r;
			shadow += (thisDepth - bias > shadowMapDepth) ? 0.0 : 1.0;
		}
	}
	shadow /= 9.0;

	shadow = (thisDepth > 1.0) ? 1.0 : shadow; // beyond the light's far plane counts as lit

	// Prevent shadow map wrapping (outside the light's box counts as lit)
	if (shadowUV_Depth.x < 0.0 || shadowUV_Depth.x > 1.0 ||
	    shadowUV_Depth.y < 0.0 || shadowUV_Depth.y > 1.0) {
		shadow = 1.0;
	}

	// Hemisphere ambient: up-facing surfaces are brighter than walls in shadow
	float upness = norm.y * 0.5 + 0.5; // 1 = facing straight up, 0.5 = sideways, 0 = facing down
	vec3 ambient = albedo * mix(0.15, 0.4, upness);

    vec3 litColor = ambient + shadow * diffuse;

	// Glassy marbles: Fresnel-weighted sky reflection with a Blinn-Phong sun highlight
	float reflectivity = texture(gbuff_normal, uvCoords).w;
	if (reflectivity > 0.0) {
		vec3 V = normalize(worldPos - cameraPos);
		vec3 R = reflect(V, norm);
		float fresnel = 0.3 + 0.7 * pow(1.0 - clamp(dot(-V, norm), 0.0, 1.0), 3.0);
		vec3 halfway = normalize(normalize(-lightDir) - V);
		float spec = pow(max(dot(norm, halfway), 0.0), 192.0) * shadow * 1.5;
		litColor = mix(litColor, texture(skybox, R).rgb, fresnel * reflectivity) + spec * reflectivity;
	}
	else {
		// Blinn-Phong, sun highlight on the course
		float specStrength = texture(color, uvCoords).a;
		vec3 toLight = normalize(-lightDir);
		vec3 toCamera = normalize(cameraPos - worldPos);
		vec3 halfway = normalize(toLight + toCamera);
		float specular = pow(max(dot(norm, halfway), 0.0), 32.0) * shadow * 0.3;
		litColor += specular * specStrength;
	}

	// Fade distant ground into the sky's horizon so floor appears infinite
	vec3 toPoint = normalize(worldPos - cameraPos);
	vec3 horizon = textureLod(skybox, normalize(vec3(toPoint.x, 0.03, toPoint.z)), 7.0).rgb;
	float fog = smoothstep(300.0, 900.0, length(worldPos - cameraPos));
	litColor = mix(litColor, horizon, fog);

	fragColor = vec4(litColor, 1.0);
}
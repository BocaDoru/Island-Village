#version 410 core

in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;
in vec4 fPosWorld;

out vec4 fColor;

//lighting
uniform	vec3 lightDir;
uniform	vec3 lightColor;

uniform vec3 bonfirePos[10];
uniform vec3 bonfireColor;
uniform int activeBonfires;

//texture
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D shadowMap;
uniform samplerCube skybox;

uniform sampler2D sandTexture;
uniform sampler2D rockTexture;
uniform sampler2D snowTexture;
uniform sampler2D waterTexture;

uniform int initMask;
uniform int fogInit;
uniform float fogDensity;

vec3 ambient;
float ambientStrength = 0.2f;
vec3 diffuse;
vec3 specular;
float specularStrength = 0.5f;
float shininess = 32.0f;

vec3 computeGenericPointLight(vec3 lightPos, vec3 lightColor, vec3 normalVec, vec3 viewDirVec) 
{
    vec3 lightDir = normalize(lightPos - fPosEye.xyz);
    float dist = length(lightPos - fPosEye.xyz);
    
    float attenuation = 1.0 / (1.0 + 0.09 * dist + 0.1 * (dist * dist));

    vec3 ambient = 0.05 * lightColor;
    vec3 diffuse = max(dot(normalVec, lightDir), 0.0) * lightColor;
    vec3 reflectDir = reflect(-lightDir, normalVec);
    vec3 specular = pow(max(dot(viewDirVec, reflectDir), 0.0), 32.0) * lightColor;

    return (ambient + diffuse + specular) * attenuation;
}

void computeLightComponents()
{		
	vec3 cameraPosEye = vec3(0.0f);//in eye coordinates, the viewer is situated at the origin
	
	//transform normal
	vec3 normalEye = normalize(fNormal);	
	
	//compute light direction
	vec3 lightDirN = normalize(lightDir);
	
	//compute view direction 
	vec3 viewDirN = normalize(cameraPosEye - fPosEye.xyz);
		
	//compute ambient light
	ambient = ambientStrength * lightColor;
	
	//compute diffuse light
	diffuse = max(dot(normalEye, lightDirN), 0.0f) * lightColor;
	
	//compute specular light
	vec3 reflection = reflect(-lightDirN, normalEye);

    if (initMask == 4) {
        specularStrength = 2.0f;
        shininess = 8.0f;
    }

    if (initMask == 3) {
        specularStrength = 0.0f; // No reflection
    }

	float specCoeff = pow(max(dot(viewDirN, reflection), 0.0f), shininess);
	specular = specularStrength * specCoeff * lightColor;
}

float computeShadow()
{
    vec3 normalizedCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;

    normalizedCoords = normalizedCoords * 0.5 + 0.5;

    if (normalizedCoords.z > 1.0f)
        return 0.0f;

    float closestDepth = texture(shadowMap, normalizedCoords.xy).r;

    float currentDepth = normalizedCoords.z;

    vec3 normalEye = normalize(fNormal);
    vec3 lightDirN = normalize(lightDir);
    float bias = max(0.005f * (1.0f - dot(normalEye, lightDirN)), 0.0005f);

    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);

    for(int x = -1; x <= 1; ++x)
    {
        for(int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, normalizedCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;        
        }    
    }
    shadow /= 9.0;

    return shadow;
}
float computeFog()
{
	float fragmentDistance = length(fPosEye.xyz);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));

    return clamp(fogFactor, 0.0f, 1.0f);
}

void main() 
{
	vec4 colorFromTexture = texture(diffuseTexture, fTexCoords);

	if (initMask == 3) {
        float height = fPosWorld.y;
        vec2 tiledCoords = fTexCoords * 20.0f; 

        vec4 sand  = texture(sandTexture, tiledCoords);
        vec4 grass = texture(diffuseTexture, tiledCoords);
        vec4 rock  = texture(rockTexture, tiledCoords);
        vec4 snow  = texture(snowTexture, tiledCoords);

        vec4 mixedColor = sand;

        float grassFactor = smoothstep(1.0, 3.0, height);
        mixedColor = mix(mixedColor, grass, grassFactor);

        float rockFactor = smoothstep(12.0, 20.0, height);
        mixedColor = mix(mixedColor, rock, rockFactor);

        float snowFactor = smoothstep(25.0, 30.0, height);
        mixedColor = mix(mixedColor, snow, snowFactor);

        colorFromTexture = mixedColor;
    }

    if (initMask == 4) {
        vec2 tiledCoords = fTexCoords * 10.0f; 

        vec4 waterColor = texture(waterTexture, tiledCoords);
        vec3 blueTint = vec3(0.0f, 0.2f, 0.8f);

        vec3 finalColor = mix(waterColor.rgb, blueTint, 0.5f); 

        colorFromTexture = vec4(finalColor, 0.7f); 
    }

	if(initMask == 1 && colorFromTexture.a < 0.1)
		discard;
	fColor = colorFromTexture;

	float shadow = computeShadow();

	computeLightComponents();

    vec3 normalN = normalize(fNormal);
    vec3 viewDirN = normalize(-fPosEye.xyz);
    
    vec3 totalPointLight = vec3(0.0f);

    for(int i = 0; i < activeBonfires; i++) 
    {
        totalPointLight += computeGenericPointLight(bonfirePos[i], bonfireColor, normalN, viewDirN);
    }
	
	vec3 baseColor = vec3(0.9f, 0.35f, 0.0f);//orange
	
	ambient *= colorFromTexture.rgb;
    diffuse *= colorFromTexture.rgb;
    specular *= texture(specularTexture, fTexCoords).rgb;

	vec3 color = min((ambient + (1.0f - shadow)*diffuse) + (1.0f - shadow)*specular, 1.0f);

    vec3 viewDirectionN = normalize(fPosEye.xyz); 
    vec3 reflection = reflect(viewDirectionN, normalN);
    vec3 colorFromSkybox = vec3(texture(skybox, reflection)).rgb;

	vec3 lighting = (ambient + (1.0f - shadow) * (diffuse + specular)) + totalPointLight;

    if (initMask == 5) {
        lighting = vec3(1.0f); // Ignore darkness/shadows, use full brightness
    }

    color = min(lighting * colorFromTexture.rgb, 1.0f);

    float fogFactor = computeFog();
    vec4 fogColor = vec4(0.5f, 0.5f, 0.5f, 1.0f);

	if (fogInit == 0)
    {
        fogFactor = 1.0f;
    }

    float alpha = colorFromTexture.a;
    
    if(initMask == 0) 
    {
        alpha = 1.0f; 
    }

    vec4 objectColor = vec4(color, alpha);

    fColor = mix(fogColor, objectColor, fogFactor);
}

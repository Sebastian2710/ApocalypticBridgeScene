#version 410 core

in vec3 fPosition;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fPosEye;
in vec4 fragPosLightSpace;

out vec4 fColor;

uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;

// moon - directional
uniform vec3 lightDir;
uniform vec3 lightColor;

// street lamp - spotlight
uniform vec3 spotLightPos;
uniform vec3 spotLightDir;
uniform vec3 spotLightColor;

// fire - pointlight
uniform vec3 pointLightPos;
uniform vec3 pointLightColor;

uniform sampler2D shadowMap; 

uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform int isPolygonal; 
uniform int isFire; 

vec3 ambient;
vec3 diffuse;
vec3 specular;
float ambientStrength = 0.2f;
float specularStrength = 0.5f;

// fog
float fogDensity = 0.05f; 
vec4 fogColor = vec4(0.02f, 0.02f, 0.05f, 1.0f);

float computeShadow(){
    vec3 normalizedCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    
    normalizedCoords = normalizedCoords * 0.5 + 0.5; 
    
    if (normalizedCoords.z > 1.0f) return 0.0f;

    float currentDepth = normalizedCoords.z;

    vec3 normal = normalize(normalMatrix * fNormal);
    vec3 lightDir = normalize(spotLightPos - fPosition);
    float bias = max(0.005f * (1.0f - dot(normal, lightDir)), 0.001f);

    float shadow = 0.0f;
    vec2 texelSize = 1.0f / textureSize(shadowMap, 0);
    for(int x = -1; x <= 1; ++x)
    {
        for(int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, normalizedCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += currentDepth - bias > pcfDepth ? 1.0f : 0.0f;        
        }    
    }
    shadow /= 9.0f;

    return shadow;
}

void computeDirLight(){
    vec4 fPosEyeLocal = view * model * vec4(fPosition, 1.0f);
    vec3 normalEye = normalize(normalMatrix * fNormal);
    vec3 lightDirN = vec3(normalize(view * vec4(lightDir, 0.0f)));
    vec3 viewDir = normalize(-fPosEyeLocal.xyz);

    if (isPolygonal == 1) {
        vec3 xTangent = dFdx(fPosEyeLocal.xyz);
        vec3 yTangent = dFdy(fPosEyeLocal.xyz);
        normalEye = normalize(cross(xTangent, yTangent));
    }

    ambient += ambientStrength * lightColor;
    diffuse += max(dot(normalEye, lightDirN), 0.0f) * lightColor;
    
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular += specularStrength * specCoeff * lightColor;
}

void computeSpotLight(){
    vec4 fPosEyeLocal = view * model * vec4(fPosition, 1.0f);
    vec3 normalEye = normalize(normalMatrix * fNormal);
    vec3 lightPosEye = vec3(view * vec4(spotLightPos, 1.0f));
    vec3 lightDirN = normalize(lightPosEye - fPosEyeLocal.xyz);
    vec3 viewDir = normalize(-fPosEyeLocal.xyz);

    if (isPolygonal == 1) {
        vec3 xTangent = dFdx(fPosEyeLocal.xyz);
        vec3 yTangent = dFdy(fPosEyeLocal.xyz);
        normalEye = normalize(cross(xTangent, yTangent));
    }

    vec3 spotDirEye = normalize(vec3(view * vec4(spotLightDir, 0.0f)));
    float theta = dot(lightDirN, normalize(-spotDirEye));
    float cutOff = cos(radians(60.0f));      
    float outerCutOff = cos(radians(80.0f)); 
    float epsilon = cutOff - outerCutOff;
    float intensity = clamp((theta - outerCutOff) / epsilon, 0.0f, 1.0f);

    float distance = length(lightPosEye - fPosEyeLocal.xyz);
    float attenuation = 1.0f / (1.0f + 0.045f * distance + 0.0075f * distance * distance);

    float shadow = computeShadow(); 
    
    vec3 lightingFactor = (1.0f - shadow) * spotLightColor * intensity * attenuation * 5.0f;

    diffuse += max(dot(normalEye, lightDirN), 0.0f) * lightingFactor;
    
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular += specularStrength * specCoeff * lightingFactor;
}

void computePointLight(){
    vec4 fPosEyeLocal = view * model * vec4(fPosition, 1.0f);
    vec3 lightPosEye = vec3(view * vec4(pointLightPos, 1.0f));
    vec3 normalEye = normalize(normalMatrix * fNormal);
    
    if (isPolygonal == 1) {
         vec3 xTangent = dFdx(fPosEyeLocal.xyz);
         vec3 yTangent = dFdy(fPosEyeLocal.xyz);
         normalEye = normalize(cross(xTangent, yTangent));
    }

    vec3 lightDirN = normalize(lightPosEye - fPosEyeLocal.xyz);
    vec3 viewDir = normalize(-fPosEyeLocal.xyz);

    float distance = length(lightPosEye - fPosEyeLocal.xyz);
    float attenuation = 1.0f / (1.0f + 0.09f * distance + 0.032f * distance * distance);

    diffuse += max(dot(normalEye, lightDirN), 0.0f) * pointLightColor * attenuation;
    
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular += specularStrength * specCoeff * pointLightColor * attenuation;
}

float computeFog(){
    float fragmentDistance = length(fPosEye.xyz);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
    return clamp(fogFactor, 0.0f, 1.0f);
}

void main() {
    ambient = vec3(0.0f);
    diffuse = vec3(0.0f);
    specular = vec3(0.0f);

    computeDirLight();   // moon
    computeSpotLight();  // street lamp + shadows
    computePointLight(); // fire

    vec4 texColor = texture(diffuseTexture, fTexCoords);
    vec4 finalStandardColor = vec4((ambient + diffuse) * texColor.rgb + specular * texture(specularTexture, fTexCoords).rgb, 1.0f);

    if (isFire == 1) {
        fColor = vec4(1.0f, 0.5f, 0.0f, 1.0f);
    } else {
        fColor = finalStandardColor;
    }
    
    float fogFactor = computeFog();
    fColor = mix(fogColor, fColor, fogFactor);
}
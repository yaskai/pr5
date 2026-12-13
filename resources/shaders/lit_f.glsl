#version 330

in vec2 fragTexCoord;
in vec2 fragTexCoord2;
in vec3 fragPosition;
in vec3 fragWorldPos;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform sampler2D texture1;
uniform float overbright;
uniform int draw_mode;

out vec4 finalColor;

const vec3 alpha_key = vec3(159.0, 91.0, 83.0) / 255.0;

void main() {
	vec4 diffuse = texture(texture0, fragTexCoord);
	/*
	float diff = length(diffuse.rgb - alpha_key);
	if(diff <= 0.0) {
		//discard;
	}
	*/
	if(diffuse.a == 0.0) discard;

	vec4 light = texture(texture1, fragTexCoord2);
	light.a = 1.0;

	if(draw_mode == 1) {
		light.rgb = vec3(1.0);
	}	

	finalColor = vec4(diffuse.rgb * light.rgb * overbright, diffuse.a);
	//vec4 final = vec4(diffuse.rgb * light.rgb * overbright, diffuse.a);
	//finalColor = final;
}


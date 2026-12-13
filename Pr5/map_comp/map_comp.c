#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
	printf("map_comp\n");

	if(argc <= 1) {
		printf("NO MAP FILE PROVIDED\n");
		return 1;
	}

	char *commands[] = { "qbsp", "vis", "light" };
	int num_commands = sizeof(commands) / sizeof(commands[0]);

	char *params[] = {
		"-bspx",
		"",
		"-bspx -world_units_per_luxel 16 -soft 5 -extra4"
	};

	char *filename_bsp = malloc(strlen(argv[1])); 
	memcpy(filename_bsp, argv[1], strlen(argv[1]));
	char *ext = strrchr(filename_bsp, '.');
	memcpy(ext+1, "bsp", strlen("bsp"));
	
	FILE *pF = fopen(argv[1], "r");
	if(!pF) {
		printf("MAP FILE NOT FOUND\n");
		return 1;
	}

	for(int i = 0; i < num_commands; i++) {
		char *filename = i ? filename_bsp : argv[1];	

		char str[256] = {0};
		sprintf(str, "%s %s %s", commands[i], params[i], filename);

		int result = system(str);
		if(result) return 1;
	}

	return 0;
}


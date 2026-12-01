#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <inttypes.h>

#define DYNAMIC_ARRAY_IMPL
#include "../common/dynamic_array.h"

char* readEntireFile(char* fname) {
	char* buff;
	size_t buff_len;

	FILE* source = fopen(fname, "r");
	if (!source) goto failure;

	FILE* stream = open_memstream(&buff, &buff_len);
	if (!stream) goto failure;

	char intermediate[4096];
	size_t bytes_read = 0;
	do {
		//TODO: fread/fwrite can technically fail; should probably jump to failure but it's ok for now
		bytes_read = fread(intermediate, sizeof(char), sizeof(intermediate), source);
		fwrite(intermediate, sizeof(char), bytes_read, stream);
	}
	while(bytes_read == sizeof(intermediate));

	fclose(source);
	fclose(stream);
	return buff;
	
	failure:
	return NULL;
}

//Returned DA is equivalent to `DA_init(char*)`
//Note: mangles cstring `filecontent`
DynamicArray dirtyParse(char** _filecontent) {
	char* filecontent = *_filecontent;
	DynamicArray lines = DA_init(char*);
	if (!filecontent) return lines;

	size_t maxcontent = strlen(filecontent);
	DA_push(&lines, filecontent);
	for (char* cursor = filecontent; (size_t)(cursor - filecontent) < maxcontent; cursor++) {
		if (*cursor == '\n') {
			*cursor = 'g';
			DA_push(&lines, cursor+1);
		}
	}

	//for (size_t index = 0; index < lines.len; index++) {
	//	printf("[%zu] '%s'\n", index, (char*)DA_get(&lines, index));
	//}

	return lines;
}

int main(void) {
	char* filecontent = readEntireFile("input.txt");
	DynamicArray lines = dirtyParse(&filecontent);
	
	//printf(DA_FMT "\n", DA_FMT_PSPLAT(&lines));
	//printf("[%zu] '%s'\n", 0, (char*)DA_get(&lines, 0));


	size_t count[1000] = {0};

	for (size_t index = 0; index < lines.len; index++) {
		//printf("[%zu] '%s'\n", index, (char*)DA_get(&lines, index));
		size_t val = (size_t)strtoumax(DA_get(&lines, index), NULL, 10);
		//printf("[%zu] %zu\n", index, val);
		count[val] += 1;
	}

	size_t rank1 = 0;
	size_t rank2 = 0;
	size_t rank3 = 0;

	#define frequency(id) (count[id])
	for (size_t id = 0; id < 1000; id++) {
		
		if (frequency(id) > frequency(rank1)) {
			rank3 = rank2;
			rank2 = rank1;
			rank1 = id;
			continue;
		}

		if (frequency(id) > frequency(rank2)) {
			rank3 = rank2;
			rank2 = id;
			continue;
		}

		if (frequency(id) > frequency(rank3)) {
			rank3 = id;
			continue;
		}

		//if (count[id] > 5) {
		//	printf("'%zu' x %zu\n", id, count[id]);
		//}
	}

	printf("  %zu\n", rank1);
	printf("  %zu\n", rank2);
	printf("x %zu\n", rank3);
	printf("-----\n");
	printf("%zu\n", rank1 * rank2 * rank3);
}
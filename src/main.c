#include <stdio.h>
#include <unistd.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "../include/filecontext.h"
#include "../include/extensions.h"

// This is probably obvious but files with no content are not counted
// towards the total line count which is why the empty test files can appear 
// to be "missing"

typedef unsigned int  u32;
typedef unsigned char u8;

// true: do not output filenames or specific information,
// only total combined file- and line count, comments included
// passed as `-q` CLI arg
static bool quiet_mode = false;

#define GREEN 			"\e[0;32m"
#define RED 			"\e[0;31m"
#define YELLOW			"\e[0;33m"
#define DEFAULT_COLOR 	"\e[0m"


static int longest_string(int argc, char** args){

	int res = 0;
	for(size_t i = 0; i < argc; i++){
		if(strlen(args[i]) > res) res = strlen(args[i]); 
	}
	return res;
}

static void print_valid_files(void){

	printf("Allowed file extensions:\n");
	
	const int padding = longest_string(n_extensions, (char**)&valid_files);
	const size_t cols = 5;
	const size_t rows = (n_extensions + cols - 1)/cols;

	sort_extensions(valid_files, n_extensions);

	for(size_t row = 0; row < rows; row++){
		printf("\n");
		for(size_t col = 0; col < cols; col++){
			size_t idx = col * rows + row;
			if(idx < n_extensions) printf("%-*s | ", padding, valid_files[idx]);
		}
	}

	printf("\n\n");
}

static void usage(const char* s){

	printf("Usage: %s [OPTIONS] <file(s)>\n\n", s);
	print_valid_files();
	exit(1);
}

static void help(void){
	
	printf("Options:\n\t "
		   "-q\t\tQuiet mode; Do not output individual file names\n"
		   "\t -h\t\tDisplay this message and exit\n"
		   "\t [-u|nothing]\tDisplay usage details and exit\n");
	exit(0);
}

static char* inspect_shebang_file(const char* str){
	
	FILE* f = fopen(str, "r");
	if(!f){
		return NULL;
	}

	char line[128];
	if(fgets(line, sizeof(line), f)){
		if(strncmp(line, "#!", 2) == 0){
			if(strstr(line, "bash") || strstr(line, "sh")){
				return ".sh";
			} else if(strstr(line, "perl")){
				return ".pl";
			}
		}
	}
	fclose(f);
	return NULL;
}

static char* get_ext(File_Context* ctx){
	
	char* shebang_ext = inspect_shebang_file(ctx->filename);
	if(shebang_ext != NULL) {
		return shebang_ext;
	} 

	if(strstr(ctx->filename, ".") != NULL)
		return strrchr(ctx->filename, '.');

	return "\'None\'";
}

static void set_file_extension(File_Context* ctx){
	ctx->extension = get_ext(ctx);
}

static bool valid_file(File_Context* ctx){
	
	char* ext = get_ext(ctx); 
	
	for(size_t i = 0; i < n_extensions; i++){
		if(strcmp(valid_files[i], ext) == 0) return true;
	}

	return false;
}

static void set_comment_prefix(File_Context* ctx){

	if(strcmp(ctx->extension, ".py")   == 0 || 
	   strcmp(ctx->extension, ".sh")   == 0 ||
	   strcmp(ctx->extension, ".bash") == 0 ||
	   strcmp(ctx->extension, ".pl")   == 0 ||
	   strcmp(ctx->extension, ".rb")   == 0) {
		ctx->prefix = CMT_POUND; 
	} else {
		ctx->prefix = CMT_SLASH;
	}
	return;
}

static bool process_file(File_Context* ctx){

	FILE* f = fopen(ctx->filename, "r");
	char* line = NULL;
	size_t len = 0;
	ssize_t read = 0;
	bool ml_comment_mode = false;
	ctx->extension = get_ext(ctx);
	
	if(f == NULL) {
		fprintf(stderr, "%s%s: No such file!%s\n", RED, ctx->filename, DEFAULT_COLOR);
		return false;
	}

	if(!valid_file(ctx)){
		return false;
	}

	printf("Processing %s\n", ctx->filename);
	while((read = getline(&line, &len, f)) != -1){
		// Skip blank line
		if((read == 0) || (read == 1 && line[0] == '\n')) continue;

		char* p = line;
		while(*p && isspace((u8) *p)){ p++; }

		switch(ctx->prefix){
			case CMT_SLASH:
				if(!ml_comment_mode && p[0] == '/' && p[1] == '/'){
					ctx->comment_lines++;
					continue;
				}
				
				if(!ml_comment_mode && p[0] == '/' && p[1] == '*'){
					ml_comment_mode = true;
				}

				if(ml_comment_mode){
					if(strstr(p, "*/") != NULL){
						ml_comment_mode = false;
					}
					ctx->comment_lines++;
					continue;
				}
				break; // case CMT_SLASH

			case CMT_POUND:
				if(!ml_comment_mode && p[0] == '#'){
					ctx->comment_lines++;
					continue;
				}

				// Python multiline comment
				if(!ml_comment_mode && strstr(p, "\'\'\'") != NULL){
					ml_comment_mode = true;
					continue;
				}

				if(ml_comment_mode){
					if(strstr(p, "\'\'\'") != NULL){
						ml_comment_mode = false;
						ctx->comment_lines++;
					}
					ctx->comment_lines++;
					continue;
				}	
				break; // case CMT_POUND
			}
		ctx->lines++;
		} 

	fclose(f);
	if(line) free(line);
	return true;
}

static u32 count_locs_total(int argc, char** args, int* invalid_files){

	u32 res = 0;
	const int max_width = longest_string(argc, args);
	*invalid_files = 0;

	File_Context ctx = { 0 };

	for(int i = 0; i < argc; i++){
		ctx.filename = args[i];
		set_file_extension(&ctx);
		set_comment_prefix(&ctx);

		if(!process_file(&ctx)){
			(*invalid_files)++;
			if(!quiet_mode){
				fprintf(stderr, "Invalid file extension %s%s%s, Skipping. . .\n", 
					RED, ctx.extension, DEFAULT_COLOR);
			}
			continue;
		}
		
		if(ctx.lines > 0 || ctx.comment_lines > 0){
			if(!quiet_mode){
				int total = ctx.lines + ctx.comment_lines;
				printf("%-*s:   Lines: %s%5u%s "
					"| Comments: %s%u%s "
					"| (Total: %s%i%s)\n", 
					max_width, ctx.filename, GREEN, ctx.lines, DEFAULT_COLOR,
					YELLOW, ctx.comment_lines, DEFAULT_COLOR,
					GREEN, total, DEFAULT_COLOR);
				}
			}

		res += ctx.lines;
		res += ctx.comment_lines;
		ctx.lines = 0;
		ctx.comment_lines = 0;
	}

	return res;
}

int main(int argc, char** argv){

	int opt;
	const char* opts = "hqu";

	while((opt = getopt(argc, argv, opts)) != -1){
		switch(opt){
			case 'u':
			default:
				usage(argv[0]);
				break;
			case 'q':
				quiet_mode = true;
				break;
			case 'h':
				help();
		}
	}
	
	int invalid_files = 0;
	int file_count = argc - optind;
	char** files = &argv[optind];
	if(file_count == 0){
		usage(argv[0]);
	}

	u32 lines = count_locs_total(file_count, files, &invalid_files);
	if(lines <= 0){
		printf("No text found in given file(s)\n");
		return 0;
	}


	printf("\n");
	printf("Files: %s%i%s (%s%i%s invalid)\n", GREEN, file_count, DEFAULT_COLOR,
			RED, invalid_files, DEFAULT_COLOR);

	printf("Lines (including comments): %s%u%s\n", GREEN, lines, DEFAULT_COLOR);
	
    return 0;
}

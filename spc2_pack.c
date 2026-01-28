//
// spc2_pack 0.6
// marshallh
// 1/18/2012
// Linux port: 2026
// v0.6: RSN support, sorted file ordering, auto game name
//

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <dirent.h>
#include <ctype.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif
#include "types.h"
#include "spc_struct.h"
#include "spc_load.h"
#include "spc2_struct.h"
#include "spc2_write.h"

/* Suppress unused result warnings */
#define IGNORE_RESULT(x) do { if(x) {} } while(0)

spc_struct		spc;
spc_idx6_table	idx6;
spc2_header		sh;
spc2_metadata	sm;

/* Structure for sorting files */
typedef struct {
	char filename[256];
	int track_num;      /* e.g., 101, 102, 201 */
	char track_suffix;  /* e.g., 'a', 'b', 'c' or '\0' */
	int track_type;     /* 0 = normal (XXX-101), 1 = bonus (XX-bYY), 2 = sample (XX-sYY) */
	u32 file_size;
} spc_file_entry;

/* Check if filename ends with .spc (case insensitive) */
static int is_spc_file(const char* name)
{
	size_t len = strlen(name);
	if (len < 5) return 0;
	const char* ext = name + len - 4;
	return (ext[0] == '.' &&
	        (ext[1] == 's' || ext[1] == 'S') &&
	        (ext[2] == 'p' || ext[2] == 'P') &&
	        (ext[3] == 'c' || ext[3] == 'C'));
}

/* Check if filename ends with .rsn (case insensitive) */
static int is_rsn_file(const char* name)
{
	size_t len = strlen(name);
	if (len < 5) return 0;
	const char* ext = name + len - 4;
	return (ext[0] == '.' &&
	        (ext[1] == 'r' || ext[1] == 'R') &&
	        (ext[2] == 's' || ext[2] == 'S') &&
	        (ext[3] == 'n' || ext[3] == 'N'));
}

/* Get file size */
static long get_file_size(const char* path)
{
	struct stat st;
	if (stat(path, &st) == 0) {
		return (long)st.st_size;
	}
	return 0;
}

/* Extract track number, suffix, and type from filename
 * e.g., "ff6-101a.spc" -> track_num=101, suffix='a', type=0 (normal)
 *       "sd3-201.spc"  -> track_num=201, suffix='\0', type=0 (normal)
 *       "ff6-b01.spc"  -> track_num=1,   suffix='\0', type=1 (bonus)
 *       "ff6-s05.spc"  -> track_num=5,   suffix='\0', type=2 (sample)
 *
 * Type 0 (normal) files come first, then type 1 (bonus), then type 2 (sample)
 */
static void parse_track_info(const char* filename, int* track_num, char* suffix, int* track_type)
{
	const char* p = filename;
	const char* dash = NULL;
	const char* num_start = NULL;
	const char* num_end = NULL;

	*track_num = 0;
	*suffix = '\0';
	*track_type = 0;

	/* Find the last dash or hyphen before .spc */
	while (*p) {
		if (*p == '-' || *p == '_') {
			dash = p;
		}
		p++;
	}

	if (dash) {
		char after_dash = tolower(*(dash + 1));

		/* Check for bonus (b) or sample (s) prefix after dash */
		if (after_dash == 'b' && isdigit(*(dash + 2))) {
			*track_type = 1;  /* bonus */
			num_start = dash + 2;
		} else if (after_dash == 's' && isdigit(*(dash + 2))) {
			*track_type = 2;  /* sample */
			num_start = dash + 2;
		} else if (isdigit(after_dash)) {
			*track_type = 0;  /* normal track */
			num_start = dash + 1;
		}
	}

	/* If we didn't find a pattern with dash, scan for last number sequence */
	if (!num_start) {
		p = filename;
		while (*p) {
			if (isdigit(*p)) {
				if (num_start == NULL || (p > filename && !isdigit(*(p-1)))) {
					num_start = p;
				}
			}
			p++;
		}
	}

	/* Extract the number */
	if (num_start) {
		num_end = num_start;
		while (isdigit(*num_end)) {
			num_end++;
		}

		char num_buf[32];
		int len = (int)(num_end - num_start);
		if (len > 0 && len < 32) {
			strncpy(num_buf, num_start, len);
			num_buf[len] = '\0';
			*track_num = atoi(num_buf);
		}

		/* Check for suffix letter after the number */
		if (isalpha(*num_end) && *num_end != '.' &&
		    tolower(*num_end) != 's' && tolower(*num_end) != 'p') {
			*suffix = tolower(*num_end);
		}
	}
}

/* Comparison function for qsort */
static int compare_spc_entries(const void* a, const void* b)
{
	const spc_file_entry* ea = (const spc_file_entry*)a;
	const spc_file_entry* eb = (const spc_file_entry*)b;

	/* First compare by track type (normal=0 first, bonus=1 second, sample=2 last) */
	if (ea->track_type != eb->track_type) {
		return ea->track_type - eb->track_type;
	}

	/* Then compare by track number */
	if (ea->track_num != eb->track_num) {
		return ea->track_num - eb->track_num;
	}

	/* If same track number, compare by suffix */
	return (int)ea->track_suffix - (int)eb->track_suffix;
}

/* Extract RSN archive to temporary directory
 * Returns: path to temp directory on success, NULL on failure
 */
static char* extract_rsn(const char* rsn_path, char* temp_dir, size_t temp_dir_size)
{
	char cmd[1024];
	int ret;

	/* Create temp directory */
#ifdef _WIN32
	snprintf(temp_dir, temp_dir_size, "%s_extracted", rsn_path);
#else
	snprintf(temp_dir, temp_dir_size, "/tmp/spc2_rsn_%d", (int)getpid());
#endif

	/* Create the directory */
#ifdef _WIN32
	snprintf(cmd, sizeof(cmd), "mkdir \"%s\" 2>nul", temp_dir);
#else
	snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", temp_dir);
#endif
	IGNORE_RESULT(system(cmd));

	/* Try unrar first, then 7z */
#ifdef _WIN32
	snprintf(cmd, sizeof(cmd), "unrar x -o+ \"%s\" \"%s\\\" >nul 2>&1", rsn_path, temp_dir);
#else
	snprintf(cmd, sizeof(cmd), "unrar x -o+ \"%s\" \"%s/\" >/dev/null 2>&1", rsn_path, temp_dir);
#endif
	ret = system(cmd);

	if (ret != 0) {
		/* Try 7z */
#ifdef _WIN32
		snprintf(cmd, sizeof(cmd), "7z x -y -o\"%s\" \"%s\" >nul 2>&1", temp_dir, rsn_path);
#else
		snprintf(cmd, sizeof(cmd), "7z x -y -o\"%s\" \"%s\" >/dev/null 2>&1", temp_dir, rsn_path);
#endif
		ret = system(cmd);
	}

	if (ret != 0) {
		printf(" Error: Could not extract RSN (need unrar or 7z)\n");
		return NULL;
	}

	return temp_dir;
}

/* Clean up extracted RSN directory */
static void cleanup_rsn(const char* temp_dir)
{
	char cmd[512];
#ifdef _WIN32
	snprintf(cmd, sizeof(cmd), "rmdir /s /q \"%s\" 2>nul", temp_dir);
#else
	snprintf(cmd, sizeof(cmd), "rm -rf \"%s\"", temp_dir);
#endif
	IGNORE_RESULT(system(cmd));
}

/* Sanitize filename - remove invalid characters */
static void sanitize_filename(char* name)
{
	char* p = name;
	while (*p) {
		/* Replace invalid filename characters */
		if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' ||
		    *p == '?' || *p == '"' || *p == '<' || *p == '>' || *p == '|') {
			*p = '_';
		}
		p++;
	}
	/* Trim trailing spaces and dots */
	p = name + strlen(name) - 1;
	while (p >= name && (*p == ' ' || *p == '.')) {
		*p = '\0';
		p--;
	}
}

/* Get game name from first SPC file */
static int get_game_name_from_spc(const char* spc_path, char* game_name, size_t max_len)
{
	spc_struct temp_spc;
	spc_idx6_table temp_idx6;

	if (spc_load((char*)spc_path, &temp_spc, &temp_idx6) != 0) {
		return -1;
	}

	/* Try extended ID666 first */
	if (temp_idx6.game_title[0] != '\0') {
		strncpy(game_name, (char*)temp_idx6.game_title, max_len - 1);
		game_name[max_len - 1] = '\0';
	}
	/* Fall back to standard ID666 */
	else if (temp_spc.tag_text.game_title[0] != '\0') {
		strncpy(game_name, (char*)temp_spc.tag_text.game_title, max_len - 1);
		game_name[max_len - 1] = '\0';
	}
	else {
		return -1;
	}

	sanitize_filename(game_name);
	return (strlen(game_name) > 0) ? 0 : -1;
}

int main(int argc, char* argv[])
{
	DIR *dir;
	struct dirent *entry;

	static spc_file_entry files[65535];
	char path[512];
	char sp2filename[512];
	char source_dir[512];
	char temp_dir[512];
	char game_name[256];
	u16 file_count = 0;
	u16 song_count = 0;
	int prev_size = 0;
	int final_size;
	int i, k, l;
	int is_rsn = 0;
	int use_game_name = 0;
	char* explicit_output = NULL;

	printf("\n spc2_pack 0.6\n-------------------------------------------\n");

	printf(" Packs multiple Super Nintendo SPC sound\n");
	printf(" files to a single SPC2 \n\n");
	printf(" SPC2 format by kevtris, packer by marshallh\n");
	printf(" mods to packer by CaitSith2\n");
	printf(" RSN support & sorting by Gnaghi\n\n");

	if(argc < 2){
		printf(" Error : No directory or RSN file specified\n");
		printf(" Usage:\n");
		printf("   spc2_pack <directory> [output.sp2]\n");
		printf("   spc2_pack <file.rsn>  [output.sp2]\n\n");
		printf(" If no output name given, uses game name from SPC metadata\n");
		printf(" Files are sorted by track number (101, 102, 101a, 101b, etc.)\n\n");
		return -1;
	}

	/* Check if explicit output filename provided */
	if (argc >= 3) {
		if (strlen(argv[2]) > 4 &&
		    strncmp(&argv[2][strlen(argv[2])-4], ".sp2", 4) == 0) {
			explicit_output = argv[2];
		}
	}

	k = 1;
	l = (explicit_output) ? 2 : argc;

StartLoop:
	file_count = song_count = prev_size = 0;
	is_rsn = 0;
	game_name[0] = '\0';
	temp_dir[0] = '\0';

	/* Check if input is an RSN file */
	if (is_rsn_file(argv[k])) {
		printf(" Extracting RSN archive: %s\n", argv[k]);
		if (extract_rsn(argv[k], temp_dir, sizeof(temp_dir)) == NULL) {
			printf(" Failed to extract RSN file\n");
			if (++k < l) goto StartLoop;
			return -1;
		}
		strcpy(source_dir, temp_dir);
		is_rsn = 1;
		printf(" Extracted to: %s\n", temp_dir);
	} else {
		strcpy(source_dir, argv[k]);
		/* Remove trailing slash if present */
		size_t len = strlen(source_dir);
		if (len > 0 && (source_dir[len-1] == '/' || source_dir[len-1] == '\\')) {
			source_dir[len-1] = '\0';
		}
	}

	/* Use POSIX directory API */
	dir = opendir(source_dir);
	if (dir == NULL) {
		printf(" Cannot open directory: %s\n", source_dir);
		if (is_rsn) cleanup_rsn(temp_dir);
		if (++k < l) goto StartLoop;
		return -1;
	}

	/* Collect all SPC files */
	while ((entry = readdir(dir)) != NULL) {
		if (is_spc_file(entry->d_name)) {
			/* Build full path to get file size */
			snprintf(path, sizeof(path), "%s/%s", source_dir, entry->d_name);
			long fsize = get_file_size(path);

			snprintf(files[file_count].filename, sizeof(files[file_count].filename), "%s", entry->d_name);
			files[file_count].file_size = fsize;

			/* Parse track info for sorting */
			parse_track_info(entry->d_name, &files[file_count].track_num,
			                 &files[file_count].track_suffix, &files[file_count].track_type);

			prev_size += fsize;
			file_count++;

			if (file_count >= 65535) {
				printf(" Warning: Maximum file count reached\n");
				break;
			}
		}
	}
	closedir(dir);

	if (file_count == 0) {
		printf(" No *.spc files in directory: %s\n", source_dir);
		if (is_rsn) cleanup_rsn(temp_dir);
		if (++k < l) goto StartLoop;
		return -1;
	}

	/* Sort files by track number and suffix */
	printf(" Sorting %d files by track number...\n", file_count);
	qsort(files, file_count, sizeof(spc_file_entry), compare_spc_entries);

	/* Get game name from first SPC file for output filename */
	snprintf(path, sizeof(path), "%s/%s", source_dir, files[0].filename);
	if (get_game_name_from_spc(path, game_name, sizeof(game_name)) == 0) {
		printf(" Game name detected: %s\n", game_name);
		use_game_name = 1;
	}

	/* Determine output filename */
	if (explicit_output) {
		strcpy(sp2filename, explicit_output);
	} else if (use_game_name && strlen(game_name) > 0) {
		snprintf(sp2filename, sizeof(sp2filename), "%s.sp2", game_name);
	} else {
		/* Fall back to directory/archive name */
		const char* base = argv[k];
		const char* p = base + strlen(base) - 1;
		/* Find last path separator */
		while (p > base && *p != '/' && *p != '\\') p--;
		if (*p == '/' || *p == '\\') p++;
		strcpy(sp2filename, p);
		/* Remove extension if present */
		char* dot = strrchr(sp2filename, '.');
		if (dot) *dot = '\0';
		strcat(sp2filename, ".sp2");
	}

	printf(" Output file: %s\n\n", sp2filename);

	/* compress everything */
	if(spc2_start())
	{
		printf(" Couldn't allocate memory for SPC2 packing\n");
		if (is_rsn) cleanup_rsn(temp_dir);
		return -1;
	}

	for(i = 0; i < file_count; i++){
		printf(" %3d. %s", i + 1, files[i].filename);
		snprintf(path, sizeof(path), "%s/%s", source_dir, files[i].filename);
		if(spc_load(path, &spc, &idx6))
		{
			printf(" - Not a valid spc file\n");
			prev_size -= files[i].file_size;
			continue;
		}
		if(!spc2_write_spc(files[i].filename, &spc, &idx6))
		{
			printf("\n");
			song_count++;
		}
		else
		{
			printf(" - Couldn't fit it into the collection\n");
			prev_size -= files[i].file_size;
		}
	}
	spc2_finish(&final_size, sp2filename, song_count);

	/* Cleanup RSN temp directory */
	if (is_rsn) {
		cleanup_rsn(temp_dir);
	}

	printf("\n Finished\n");
	printf(" Packed %d files that took %dkb into %dkb\n",
		song_count, prev_size/1024, final_size/1024);
	if(file_count!=song_count)
		printf(" Couldn't fit remaining %d files into collection\n",
			file_count-song_count);

	if(++k<l)
		goto StartLoop;

	return 0;
}

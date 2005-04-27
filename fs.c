#include "types.h"
#include "os.h"
#include "malloc.h"
#include "string.h"
#include "diag.h"
#include "mimetype/mimetype.h"

#include "fs.h"

static struct dir *root;

// A copy of the first len characters of name (NULL when there is no room)
static char *copy_name(const char *name, size_t len){
	char *copy = malloc(len + 1);
	if(copy != NULL){
		memcpy(copy, name, len);
		copy[len] = '\0';
	}
	return copy;
}

// A new, empty directory (NULL when there is no room)
static struct dir *new_dir(const char *name, size_t len){
	struct dir *dir = malloc(sizeof(struct dir));
	if(dir == NULL){
		return NULL;
	}
	dir->name = copy_name(name, len);
	if(dir->name == NULL){
		free(dir);
		return NULL;
	}
	dir->dirs = NULL;
	dir->files = NULL;
	dir->dir_c = 0;
	dir->file_c = 0;
	return dir;
}

void memfs_init(void){
	root = new_dir("/", 1);
}

// The directory in dir called the first len characters of name (NULL when there is none)
static struct dir *child_dir(struct dir *dir, const char *name, size_t len){
	for(int b = 0; b < dir->dir_c; b++){
		if(strlen(dir->dirs[b]->name) == len && strncmp(dir->dirs[b]->name, name, len) == 0){
			return dir->dirs[b];
		}
	}
	return NULL;
}

struct dir *find_dir(const char *path){
	struct dir *dir = root;
	if(dir == NULL){
		return NULL;
	}
	while(1){
		while(*path == '/') path++;
		if(*path == '\0'){
			return dir;
		}
		size_t len = strcspn(path, "/");
		if((dir = child_dir(dir, path, len)) == NULL){
			return NULL;
		}
		path += len;
	}
}

struct file *find_file(const char *path,mimetype_t mimetype){
	struct dir *dir = root;
	if(dir == NULL){
		return NULL;
	}
	while(1){
		while(*path == '/') path++;
		if(*path == '\0'){
			return NULL; // (a directory, not a file)
		}
		size_t len = strcspn(path, "/");
		if(path[len] == '\0'){
			// the file's name: it must be the right mimetype too
			for(int b = 0; b < dir->file_c; b++){
				struct file *file = dir->files[b];
				if(strlen(file->name) == len && strncmp(file->name, path, len) == 0
					&& file->mimetype.class == mimetype.class && file->mimetype.type == mimetype.type){
					return file;
				}
			}
			return NULL;
		}
		if((dir = child_dir(dir, path, len)) == NULL){
			return NULL;
		}
		path += len;
	}
}

int create_dir(const char *name,const char *path){
	struct dir *dir = find_dir(path);
	if(dir == NULL){
		return -1;
	}
	struct dir **grown = realloc(dir->dirs, sizeof(struct dir *) * (dir->dir_c + 1));
	if(grown == NULL){
		return -1;
	}
	dir->dirs = grown;
	if((dir->dirs[dir->dir_c] = new_dir(name, strlen(name))) == NULL){
		return -1;
	}
	dir->dir_c++;
	return 0;
}

int create_file(const char *name,const char *path,mimetype_t mimetype){
	struct dir *dir = find_dir(path);
	if(dir == NULL){
		return -1;
	}
	struct file **grown = realloc(dir->files, sizeof(struct file *) * (dir->file_c + 1));
	if(grown == NULL){
		return -1;
	}
	dir->files = grown;
	struct file *file = malloc(sizeof(struct file));
	if(file == NULL){
		return -1;
	}
	if((file->name = copy_name(name, strlen(name))) == NULL){
		free(file);
		return -1;
	}
	file->mimetype = mimetype;
	file->length = 0;
	file->data = NULL;
	dir->files[dir->file_c++] = file;
	return 0;
}

int vfs_create_file(const char *name,const char *path){
	return create_file(name,path,(mimetype_t){0,0});
}

int touch(const char *path, mimetype_t mimetype){
	const char *slash = strrchr(path, '/');
	if(slash == NULL || slash[1] == '\0'){
		return -1; // (no file name)
	}
	// the directory: everything before the last slash (/ when that is the first)
	char *dir = copy_name(path, slash == path ? 1 : (size_t)(slash - path));
	if(dir == NULL){
		return -1;
	}
	int result = create_file(slash + 1, dir, mimetype);
	free(dir);
	return result;
}

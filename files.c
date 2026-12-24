//              ---- files.c ----
// this source code (making up part of the memfs driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// The files. There aren't really any directories: a file's name is all of its path, and any
// that has a "/" in it can be made

#include "stdlib.h"
#include "string.h"

#include "files.h"

#define MAX_MEMORY (8 * 1024 * 1024) // for everything that's in them

struct file {
	struct file *next;
	char *data;
	size_t size;
	size_t room; // how much memory data has
	char path[]; // (as clean_path makes them)
};

static struct file *files = NULL;
static size_t used = 0; // (all of the files' room)

// "//a///b" is "a/b". false: it isn't a file's path
static bool clean_path(const char *path, char clean[VFS_PATH_MAX]){
	size_t length = 0;
	for(size_t i = 0; i < VFS_PATH_MAX && path[i] != '\0'; i++){
		if(path[i] != '/' || (length > 0 && clean[length - 1] != '/')){
			clean[length++] = path[i];
		}
	}
	if(length == 0 || length == VFS_PATH_MAX || clean[length - 1] == '/'){
		return false;
	}
	clean[length] = '\0';
	return true;
}

// (the pointer to it, so that it can be taken out. What that points to is NULL if there isn't one)
static struct file **find(const char *path){
	struct file **f = &files;
	while(*f != NULL && strcmp((*f)->path, path) != 0){
		f = &(*f)->next;
	}
	return f;
}

// Is one of these the other's directory ? Then they can't both be files
static bool is_inside(const char *path, const char *directory){
	const size_t length = strlen(directory);
	return strncmp(path, directory, length) == 0 && path[length] == '/';
}

static bool can_make(const char *path){
	for(const struct file *f = files; f != NULL; f = f->next){
		if(is_inside(path, f->path) || is_inside(f->path, path)){
			return false;
		}
	}
	return true;
}

static struct file *make(const char *path){
	struct file *f = malloc(sizeof(struct file) + strlen(path) + 1);
	if(f != NULL){
		*f = (struct file){ .next = files };
		strcpy(f->path, path);
		files = f;
	}
	return f;
}

static void empty(struct file *f){
	free(f->data);
	used -= f->room;
	f->data = NULL;
	f->size = f->room = 0;
}

static void delete(struct file **p){
	struct file *f = *p;
	*p = f->next;
	empty(f);
	free(f);
}

// Make it at least this big. What's new is all 0
static bool grow(struct file *f, size_t size){
	if(size > f->room){
		const size_t others = used - f->room;
		if(size > MAX_MEMORY - others){
			return false;
		}
		// (twice as much, so that it isn't copied each time. But not if that's too much)
		size_t room = (size > f->room * 2) ? size : f->room * 2;
		room = (room > MAX_MEMORY - others) ? size : room;
		char *data = realloc(f->data, room);
		if(data == NULL){
			return false;
		}
		f->data = data;
		f->room = room;
		used = others + room;
	}
	if(size > f->size){
		memset(f->data + f->size, 0, size - f->size);
		f->size = size;
	}
	return true;
}

vfs_file_status files_read(const vfs_file_ask *ask, void *to, u32 *count, u64 *size){
	char path[VFS_PATH_MAX];
	const struct file *f = clean_path(ask->path, path) ? *find(path) : NULL;
	if(f == NULL){
		return vfs_file_not_found;
	}
	*size = f->size;
	if(ask->offset < f->size){
		const u64 left = f->size - ask->offset;
		*count = (left < ask->count) ? left : ask->count;
		memcpy(to, f->data + ask->offset, *count);
	}
	return vfs_file_ok;
}

vfs_file_status files_write(const vfs_file_ask *ask, u64 *size){
	char path[VFS_PATH_MAX];
	if(!clean_path(ask->path, path)){
		return vfs_file_not_found;
	}
	struct file **p = find(path);
	struct file *f = *p;
	const bool new = (f == NULL);
	if(new){
		if(!(ask->flags & VFS_FILE_CREATE) || (ask->flags & VFS_FILE_DELETE)){
			return vfs_file_not_found;
		}
		if(!can_make(path)){
			return vfs_file_error;
		}
		f = make(path);
		if(f == NULL){
			return vfs_file_full;
		}
	}else if(ask->flags & VFS_FILE_NEW){
		return vfs_file_exists;
	}else if(ask->flags & VFS_FILE_DELETE){
		delete(p);
		return vfs_file_ok;
	}
	if(ask->flags & VFS_FILE_TRUNCATE){
		empty(f);
	}
	const u64 at = (ask->flags & VFS_FILE_APPEND) ? f->size : ask->offset;
	if(ask->count > 0){
		if(at > MAX_MEMORY || !grow(f, at + ask->count)){
			if(new){
				delete(find(path));
			}
			return vfs_file_full;
		}
		memcpy(f->data + at, ask->data, ask->count);
	}
	*size = f->size;
	return vfs_file_ok;
}

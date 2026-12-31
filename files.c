//              ---- files.c ----
// this source code (making up part of the memfs driver)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// The files, and directories. They're all in one list, and each one's name is all of its path

#include "stdlib.h"
#include "string.h"
#include "time.h"

#include "sys/os.h"

#include "files.h"

#define MIN_MEMORY (8 * 1024 * 1024)
#define PAGE 4096

struct file {
	struct file *next;
	char *data;
	size_t size;
	size_t room; // how much memory data has
	u32 time; // when it was last changed
	bool directory;
	bool link; // (data is where it goes)
	char path[]; // (as clean_path makes them)
};

static struct file *files = NULL;
static size_t used = 0; // (all of the files' room)
static size_t max_memory = MIN_MEMORY; // the most that can be

// Files can have a quarter of the memory that's free when we start, if that's more than MIN_MEMORY
void files_init(void){
	const size_t quarter = memory_unused() / 4;
	if(quarter > MIN_MEMORY / PAGE){
		max_memory = quarter * PAGE;
	}
}

// "//a///b/" is "a/b", and "/" is "". false: it's too long
static bool clean_path(const char *path, char clean[VFS_PATH_MAX]){
	size_t length = 0;
	for(size_t i = 0; i < VFS_PATH_MAX && path[i] != '\0'; i++){
		if(path[i] != '/' || (length > 0 && clean[length - 1] != '/')){
			clean[length++] = path[i];
		}
	}
	if(length == VFS_PATH_MAX){
		return false;
	}
	if(length > 0 && clean[length - 1] == '/'){
		length--;
	}
	clean[length] = '\0';
	return true;
}

// Can't it be a file's ?
static bool ends_in_slash(const char *path){
	const size_t length = strnlen(path, VFS_PATH_MAX);
	return length > 0 && path[length - 1] == '/';
}

// (the pointer to it, so that it can be taken out. What that points to is NULL if there isn't one)
static struct file **find(const char *path){
	struct file **f = &files;
	while(*f != NULL && strcmp((*f)->path, path) != 0){
		f = &(*f)->next;
	}
	return f;
}

// What it's called, without the directory that it's in
static const char *name_of(const struct file *f){
	const char *slash = strrchr(f->path, '/');
	return (slash != NULL) ? slash + 1 : f->path;
}

// Is it in this directory ? (Not in one that's in there)
static bool is_in(const struct file *f, const char *directory){
	const size_t length = strlen(directory);
	const size_t ours = name_of(f) - f->path; // (with a "/", unless it's the root one)
	return (length == 0) ? ours == 0 : (ours == length + 1 && strncmp(f->path, directory, length) == 0);
}

// Is there a directory for this to be in ?
static bool has_directory(const char *path){
	char directory[VFS_PATH_MAX];
	const char *slash = strrchr(path, '/');
	if(slash == NULL){
		return true;
	}
	memcpy(directory, path, slash - path);
	directory[slash - path] = '\0';
	const struct file *f = *find(directory);
	return f != NULL && f->directory;
}

// Is there a link before the end of this ? (last: or is it one ?) VFS follows them, so it needs to know how much of
// the path is up to it (in size), and where it goes
static bool find_link(const char *path, bool last, void *to, u32 *count, u64 *size){
	char start[VFS_PATH_MAX], clean[VFS_PATH_MAX];
	const size_t length = strnlen(path, VFS_PATH_MAX - 1);
	for(size_t i = 1; i <= length; i++){
		if((path[i] != '/' && i < length) || path[i - 1] == '/' || (i == length && !last)){
			continue;
		}
		memcpy(start, path, i);
		start[i] = '\0';
		const struct file *f = clean_path(start, clean) ? *find(clean) : NULL;
		if(f == NULL){
			return false;
		}
		if(f->link){
			memcpy(to, f->data, f->size);
			*count = f->size;
			*size = i;
			return true;
		}
	}
	return false;
}

static struct file *make(const char *path){
	struct file *f = malloc(sizeof(struct file) + strlen(path) + 1);
	if(f != NULL){
		*f = (struct file){ .next = files, .time = time(NULL) };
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
		if(size > max_memory - others){
			return false;
		}
		// (twice as much, so that it isn't copied each time. But not if that's too much)
		size_t room = (size > f->room * 2) ? size : f->room * 2;
		room = (room > max_memory - others) ? size : room;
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
	if(find_link(ask->path, true, to, count, size)){
		return vfs_file_link;
	}
	if(!clean_path(ask->path, path)){
		return vfs_file_not_found;
	}
	const struct file *f = *find(path);
	if(path[0] == '\0' || (f != NULL && f->directory)){
		return vfs_file_is_directory;
	}
	if(f == NULL || ends_in_slash(ask->path)){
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

vfs_file_status files_list(const vfs_file_ask *ask, vfs_file_entry *to, u32 *count, u64 *size){
	char path[VFS_PATH_MAX];
	if(find_link(ask->path, !(ask->flags & VFS_FILE_NO_FOLLOW), to, count, size)){
		return vfs_file_link;
	}
	if(!clean_path(ask->path, path)){
		return vfs_file_not_found;
	}
	const struct file *one = *find(path); // (if it's a file, it's just that)
	if(path[0] != '\0' && one == NULL){
		return vfs_file_not_found;
	}
	if((ask->flags & VFS_FILE_ITSELF) && (one == NULL || one->directory)){
		const vfs_file_entry e = { .directory = VFS_ENTRY_DIRECTORY, .time = (one != NULL) ? one->time : 0 };
		*count = (ask->offset == 0 && ask->count >= sizeof(e)) ? sizeof(e) : 0;
		memcpy(to, &e, *count);
		return vfs_file_ok;
	}
	const u32 max = ((ask->count < VFS_FILE_READ_MAX) ? ask->count : VFS_FILE_READ_MAX) / sizeof(vfs_file_entry);
	u64 skip = ask->offset;
	u32 done = 0;
	for(const struct file *f = files; f != NULL && done < max; f = f->next){
		if((one != NULL && !one->directory) ? f != one : !is_in(f, path)){
			continue;
		}
		if(skip > 0){
			skip--;
			continue;
		}
		vfs_file_entry e = {
			.size = f->size,
			.directory = f->directory ? VFS_ENTRY_DIRECTORY : f->link ? VFS_ENTRY_LINK : VFS_ENTRY_FILE,
			.time = f->time,
		};
		strcpy(e.name, name_of(f));
		memcpy(&to[done++], &e, sizeof(e));
	}
	*count = done * sizeof(vfs_file_entry);
	return vfs_file_ok;
}

// Make or delete a directory
static vfs_file_status change_directory(const char *path, u32 flags){
	struct file **p = find(path);
	if(path[0] == '\0'){
		return (flags & VFS_FILE_DELETE) ? vfs_file_error : vfs_file_exists;
	}
	if(flags & VFS_FILE_DELETE){
		if(*p == NULL){
			return vfs_file_not_found;
		}
		if(!(*p)->directory){
			return vfs_file_not_directory;
		}
		for(const struct file *f = files; f != NULL; f = f->next){
			if(is_in(f, path)){
				return vfs_file_not_empty;
			}
		}
		delete(p);
		return vfs_file_ok;
	}
	if(*p != NULL){
		return vfs_file_exists;
	}
	if(!(flags & VFS_FILE_CREATE) || !has_directory(path)){
		return vfs_file_not_found;
	}
	struct file *f = make(path);
	if(f == NULL){
		return vfs_file_full;
	}
	f->directory = true;
	return vfs_file_ok;
}

// Give one another path. (Only this one: not what's in it.) It can move
static bool set_path(struct file **p, const char *path){
	struct file *f = realloc(*p, sizeof(struct file) + strlen(path) + 1);
	if(f == NULL){
		return false;
	}
	strcpy(f->path, path);
	*p = f;
	return true;
}

static vfs_file_status rename_file(const char *old, const vfs_file_ask *ask){
	char new[VFS_PATH_MAX], path[VFS_PATH_MAX * 2];
	const size_t length = strlen(old);
	if(ask->count == 0 || ask->data[ask->count - 1] != '\0' || !clean_path(ask->data, new) || old[0] == '\0' || new[0] == '\0'){
		return vfs_file_bad_name;
	}
	struct file **from = find(old), **to = find(new);
	if(*from == NULL || !has_directory(new)){
		return vfs_file_not_found;
	}
	if(strcmp(old, new) == 0){
		return vfs_file_ok;
	}
	if(*to != NULL && ((*to)->directory || (*from)->directory)){
		return vfs_file_exists;
	}
	if(strncmp(new, old, length) == 0 && new[length] == '/'){
		return vfs_file_bad_name; // (it can't be in itself)
	}
	// Those that are in it have longer ones too
	for(struct file **p = &files; *p != NULL; p = &(*p)->next){
		if(strncmp((*p)->path, old, length) == 0 && (*p)->path[length] == '/' && strlen(new) + strlen((*p)->path + length) >= VFS_PATH_MAX){
			return vfs_file_bad_name;
		}
	}
	if(*to != NULL){
		delete(to);
		from = find(old); // (it could have been after that one)
	}
	if(!set_path(from, new)){
		return vfs_file_full;
	}
	for(struct file **p = &files; *p != NULL; p = &(*p)->next){
		if(strncmp((*p)->path, old, length) == 0 && (*p)->path[length] == '/'){
			strcpy(path, new);
			strcat(path, (*p)->path + length);
			if(!set_path(p, path)){
				return vfs_file_full;
			}
		}
	}
	return vfs_file_ok;
}

vfs_file_status files_write(const vfs_file_ask *ask, void *to, u32 *count, u64 *size){
	char path[VFS_PATH_MAX];
	// (these are for the link itself)
	const bool last = !(ask->flags & (VFS_FILE_NEW | VFS_FILE_DELETE | VFS_FILE_RENAME | VFS_FILE_DIRECTORY | VFS_FILE_TIME | VFS_FILE_MODE | VFS_FILE_OWNER));
	if(find_link(ask->path, last, to, count, size)){
		return vfs_file_link;
	}
	*count = ask->count;
	if(!clean_path(ask->path, path)){
		return vfs_file_not_found;
	}
	if(ask->flags & VFS_FILE_RENAME){
		return rename_file(path, ask);
	}
	if(ask->flags & VFS_FILE_DIRECTORY){
		return change_directory(path, ask->flags);
	}
	struct file **p = find(path);
	struct file *f = *p;
	if(ask->flags & VFS_FILE_TIME){
		if(f != NULL){
			f->time = ask->offset;
		}
		return (f != NULL || path[0] == '\0') ? vfs_file_ok : vfs_file_not_found; // (the top one doesn't have one)
	}
	if(path[0] == '\0' || (f != NULL && f->directory)){
		return (ask->flags & VFS_FILE_NEW) ? vfs_file_exists : vfs_file_is_directory;
	}
	if(ends_in_slash(ask->path)){
		return vfs_file_not_found;
	}
	const bool new = (f == NULL);
	if(new){
		if(!(ask->flags & VFS_FILE_CREATE) || (ask->flags & VFS_FILE_DELETE)){
			return vfs_file_not_found;
		}
		if(!has_directory(path)){
			return vfs_file_not_found;
		}
		f = make(path);
		if(f == NULL){
			return vfs_file_full;
		}
		f->link = (ask->flags & VFS_FILE_LINK) != 0;
	}else if(ask->flags & VFS_FILE_NEW){
		return vfs_file_exists;
	}else if(ask->flags & VFS_FILE_DELETE){
		delete(p);
		return vfs_file_ok;
	}
	if(ask->flags & VFS_FILE_TRUNCATE){
		empty(f);
	}
	f->time = time(NULL);
	const u64 at = (ask->flags & VFS_FILE_APPEND) ? f->size : ask->offset;
	if(ask->count > 0){
		if(at > max_memory || !grow(f, at + ask->count)){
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

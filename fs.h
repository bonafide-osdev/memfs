#ifndef memfs_fs_h
#define memfs_fs_h

#include "types.h"
#include "mimetype/mimetype.h"
#include "vfs/vfs.h"

struct file {
	mimetype_t mimetype;
	u32 length;
	char *name;
	char *data;
};

struct dir {
	char *name;
	struct dir **dirs;
	struct file **files;
	int dir_c;
	int file_c;
};

struct file_handler {
	struct file *file;
	u64 vfs_id;
	u8 mode;
};

// Paths are /dir/.../name, from memfs's root, /

void memfs_init(void);
int create_dir(const char *name,const char *path);	// 0 when made, -1 when not
int vfs_create_file(const char *name,const char *path);	// 0 when made, -1 when not (no mimetype)
struct dir *find_dir(const char *path);	// NULL when there is none
struct file *find_file(const char *path,mimetype_t mimetype);	// NULL when there is none
int create_file(const char *name,const char *path,mimetype_t mimetype);	// 0 when made, -1 when not
int touch(const char *path, mimetype_t mimetype);	// creates the file path names: 0 when made, -1 when not

void memfs_open(vfs_fs_file_request *ffr,const char *path);	// opens path for the VFS, and answers it
void memfs_read(vfs_fs_file_request *ffr);	// reads from an open file for the VFS, and answers it
void memfs_size(vfs_fs_file_request *ffr);	// an open file's size for the VFS, and answers it

#endif

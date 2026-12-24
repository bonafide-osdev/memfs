//              ---- files.h ----
// this source code (making up part of the memfs driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef files_h
#define files_h

#include "vfs/file.h"

// Do what VFS asks, for a program. They return its status. size is how big the file is then
vfs_file_status files_read(const vfs_file_ask *ask, void *to, u32 *count, u64 *size);
// (a directory is there if there's a file in it. count is in bytes)
vfs_file_status files_list(const vfs_file_ask *ask, vfs_file_entry *to, u32 *count);
vfs_file_status files_write(const vfs_file_ask *ask, u64 *size);

#endif

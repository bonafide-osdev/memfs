//              ---- files.h ----
// this source code (making up part of the memfs driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifndef files_h
#define files_h

#include "vfs/file.h"

// See how much memory they can have
void files_init(void);

// Do what VFS asks, for a program. They return its status. size is how big the file is then. If it's vfs_file_link,
// to has where that goes, and size is how much of the path is up to it
vfs_file_status files_read(const vfs_file_ask *ask, void *to, u32 *count, u64 *size);
// (count is in bytes)
vfs_file_status files_list(const vfs_file_ask *ask, vfs_file_entry *to, u32 *count, u64 *size);
// (this makes and deletes directories too)
vfs_file_status files_write(const vfs_file_ask *ask, void *to, u32 *count, u64 *size);

#endif

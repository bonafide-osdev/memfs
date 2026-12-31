//              ---- main.c ----
// this source code (making up part of the memfs driver)
// is copyright 2008 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only

// A file system that's only in memory, so it's empty at each boot. It's ":mem:" in paths

#include "sys/os.h"
#include "stdio.h"
#include "string.h"
#include "devmgr/devmgr.h"
#include "vfs/fs.h"

#include "files.h"

// Any of the packets that devmgr or VFS sends
union packet {
	devmgr_packet header; // (VFS's is the same)
	devmgr_driver_engine_connect engine;
	vfs_file_ask file;
	char data[sizeof(vfs_file_ask) + VFS_FILE_READ_MAX];
};

static cap_id vfs = { 0 }; // (once it has us)

static void engine_connected(cap_id engine){
	vfs = engine;
	const vfs_fs_register vfr = {
		.header = { VFS_FS_REGISTER, sizeof(vfr) - sizeof(vfs_packet) },
		.read = true,
		.write = true,
		.disk = false,
		.name = "mem",
		.type = "memfs",
	};
	if(!ipc_reply(vfs, (void *)&vfr, sizeof(vfr), NULL, 0)){
		printf("MemFS: couldn't talk to VFS\n");
	}
}

static void handle_file(vfs_file_ask *ask){
	static union {
		vfs_file_answer answer;
		char data[sizeof(vfs_file_answer) + VFS_FILE_READ_MAX];
	} r;
	r.answer = (vfs_file_answer){ .uid = ask->uid };
	if(ask->flags & VFS_FILE_SHARES){
		r.answer.status = vfs_file_no_owners;
	}else if(ask->header.type == VFS_FILE_LIST){
		r.answer.status = files_list(ask, (vfs_file_entry *)r.answer.data, &r.answer.count, &r.answer.size);
	}else if(ask->header.type == VFS_FILE_SYNC){
		r.answer.status = vfs_file_ok; // (nothing makes these safe)
	}else if(ask->header.type == VFS_FILE_READ){
		r.answer.status = files_read(ask, r.answer.data, &r.answer.count, &r.answer.size);
	}else{
		r.answer.status = files_write(ask, r.answer.data, &r.answer.count, &r.answer.size);
	}
	const bool link = (r.answer.status == vfs_file_link);
	if(!link && r.answer.status != vfs_file_ok){
		r.answer.count = 0;
	}
	const size_t size = sizeof(r.answer) + ((link || ask->header.type != VFS_FILE_WRITE) ? r.answer.count : 0);
	r.answer.header = (vfs_packet){ ask->header.type, size - sizeof(vfs_packet) };
	if(!ipc_reply(vfs, &r, size, NULL, 0)){
		printf("MemFS: couldn't talk to VFS\n");
	}
}

// Is it one of VFS's, with all of its data ?
static bool is_file_ask(const union packet *p, size_t size){
	if(size < sizeof(p->file) || p->file.count > VFS_FILE_READ_MAX){
		return false;
	}
	return ((p->header.type == VFS_FILE_READ || p->header.type == VFS_FILE_LIST || p->header.type == VFS_FILE_SYNC) && size == sizeof(p->file))
		|| (p->header.type == VFS_FILE_WRITE && size - sizeof(p->file) == p->file.count);
}

int main(void){
	files_init();
	if(!devmgr_driv_init("MemFS", "FS", "DISK")){
		printf("MemFS: FAILED TO INIT DevMgr\n");
		return 1;
	}
	if(devmgr_dev_add_nonPnP(1) == 0){
		printf("MemFS: devmgr doesn't want us\n");
		return 1;
	}
	while(1){
		static union packet p;
		cap_id from = { CAP_ALL };
		size_t size = ipc_recv(&from, &p, sizeof(p), NULL, 0, true);
		if(size == 0){
			yield(); // (NPM's doesn't wait)
		}else if(from.id == devmgr_get_cap().id && size == sizeof(p.engine) && p.header.type == DEVMGR_DRIVER_ENGINE_CONNECT){
			engine_connected(p.engine.cap);
		}else if(vfs.id != 0 && from.id == vfs.id && is_file_ask(&p, size)){
			handle_file(&p.file);
		}else{
			printf("MemFS: not sure what to do with 0x%x (%u bytes)\n", (unsigned)p.header.type, (unsigned)size);
		}
	}
}

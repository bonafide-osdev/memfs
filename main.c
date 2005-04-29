#include "types.h"
#include "diag.h"
#include "os.h"
#include "threads.h"
#include "vfs/vfs.h"

#include "fs.h"

// Registers our device with the VFS
static void reg_me(void){
	thread_num vfs = get_vfs();
	drivereg_request drive_reg;
	drive_reg.ownfs = 1; // we're going to be a device driver and FS handler
	drive_reg.device_handler = who_am_i(); // we handle our own device
	drive_reg.did = 0; // oh yeah just the 1 device
	send_ipc(vfs, VFS_dev_add_dev, &drive_reg, sizeof(drivereg_request), NULL, 0);
}


void entry(void)
{
	u32 code;
	thread_num vfs;
	vfs_fs_file_request request;
	static char path[MAX_PATH];	// (an OPEN's path and file name)

	set_ipc_name("memfs");
	
	vfs = get_vfs();
	reg_me();
	memfs_init();

	while (1)
	{
		receive_ipc_from(vfs, &code, &request, sizeof(vfs_fs_file_request), NULL, 0);

		switch (code)
		{
			case VFS_dev_file_op:
				if(request.type == OPEN){
					// path + file follow
					receive_ipc_from(vfs, &code, path, sizeof(path), NULL, 0);
					path[sizeof(path) - 1] = '\0';
					if(find_file(path,request.mimetype) == NULL && (request.mode & 2) == 2){
						touch(path,request.mimetype); // attempt to create file
					}
					memfs_open(&request,path); // (answers no such file when there isn't one)
				}else if(request.type == READ){
					// (reading isn't done yet: every read is refused)
					request.fs_id = 0; // error
					request.length = VFS_err_invalid_file_handler;
					send_ipc( vfs, VFS_dev_file_op, &request, sizeof(vfs_fs_file_request), NULL, 0);
				}else{
					dprintf("unknown type %i\n",(int)request.type);
				}
				break;
			default:
				dprintf("Got 0x%x from VFS\nDont know what to do\n",(unsigned)code);
				break;
		}
	}
}

#include "types.h"
#include "diag.h"
#include "os.h"
#include "threads.h"
#include "vfs/vfs.h"

#include "fs.h"

// Registers our device with the VFS
static void reg_me(void){
	pid_t vfs = get_vfs();
	drivereg_request drive_reg;
	drive_reg.ownfs = 1; // we're going to be a device driver and FS handler
	drive_reg.did = 0; // oh yeah just the 1 device
	post_ipc(vfs, VFS_dev_add_dev, &drive_reg, sizeof(drivereg_request), NULL, 0);
}


void entry(void)
{
	pid_t vfs;
	vfs_fs_file_request request;
	static char path[MAX_PATH];	// (an OPEN's path and file name)

	set_ipc_name("memfs");
	
	vfs = get_vfs();
	reg_me();
	memfs_init();

	while (1)
	{
		struct ipc_mesg ipc_in = { .to = vfs, .copy_data = &request, .copy_length = sizeof(vfs_fs_file_request) };
		receive_ipc(&ipc_in);

		switch (ipc_in.message)
		{
			case VFS_dev_file_op:
				if(request.type == OPEN){
					// path + file follow
					struct ipc_mesg name = { .to = vfs, .copy_data = path, .copy_length = sizeof(path) };
					receive_ipc(&name);
					path[sizeof(path) - 1] = '\0';
					if(find_file(path,request.mimetype) == NULL && (request.mode & 2) == 2){
						touch(path,request.mimetype); // attempt to create file
					}
					memfs_open(&request,path); // (answers no such file when there isn't one)
				}else if(request.type == READ){
					memfs_read(&request);
				}else if(request.type == GETFILESZ){
					memfs_size(&request);
				}else{
					dprintf("unknown type %i\n",(int)request.type);
				}
				break;
			default:
				dprintf("Got 0x%x from VFS\nDont know what to do\n",(unsigned)ipc_in.message);
				break;
		}
	}
}

#include "types.h"
#include "diag.h"
#include "os.h"
#include "threads.h"
#include "vfs/vfs.h"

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
	
	thread_num sender;
	vfs_fs_file_request request;

	set_ipc_name("memfs");
	
	reg_me();

	while (1)
	{
		receive_ipc(&sender, &code, &request, sizeof(vfs_fs_file_request), NULL, 0);

		switch (code)
		{
			default:	// (nothing is handled yet: file operations are ignored)
				break;
		}
	}
}

#include "types.h"
#include "diag.h"
#include "os.h"
#include "threads.h"
#include "vfs/vfs.h"

// The paths a request's CODE_vfs_request_paths brings (path1, then path2)
#define PATHS_SIZE	(2 * MAX_PATH)
static char paths[PATHS_SIZE];

// Registers our device with the VFS
static void reg_me(void){
	thread_num vfs = get_vfs();
	drivereg_request drive_reg;
	drive_reg.ownfs = 1; // we're going to be a device driver and FS handler
	drive_reg.device_handler = who_am_i(); // we handle our own device
	drive_reg.did = 0; // oh yeah just the 1 device
	send_ipc(vfs, CODE_vfs_add_drive, &drive_reg, sizeof(drivereg_request), NULL, 0);
}


void entry(void)
{
	u32 code;
	
	thread_num sender;
	vfs_fs_request request;

	set_ipc_name("memfs");
	
	reg_me();

	while (1)
	{
		receive_ipc(&sender, &code, &request, sizeof(vfs_fs_request), NULL, 0);

		switch (code)
		{
			case CODE_vfs_request:
				// (the paths follow: svn didn't take them, so they came as an extra message)
				receive_ipc_from(sender, &code, NULL, 0, paths, PATHS_SIZE);
				if (code != CODE_vfs_request_paths)
				{
					dprintf("CODE_vfs_request not followed by CODE_vfs_request_paths!\n");
				}
				// (nothing is stored yet: writes are accepted, everything else fails)
				if (request.type == WRITE)
				{
					send_ipc(sender, 0x01, NULL, 0, NULL, 0);
				}
				else
				{
					send_ipc(sender, 0x00, NULL, 0, NULL, 0);
				}
				break;

			case CODE_vfs_request_paths:
				dprintf("Extraneous CODE_vfs_request_paths IPC\n");	// CODE_vfs_request_paths should always immediately follow a CODE_vfs_request
				break;
			default:
				send_ipc(sender, 0, NULL, 0, NULL, 0);
				break;
		}
	}
}

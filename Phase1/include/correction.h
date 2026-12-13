#ifndef __CORRECTION_H__
#define __CORRECTION_H__

/* Prototypes of functions implemented in binaries/libdsmexec_correction.a
 * Do not change anything in this file.
 *
 * These functions can be used, but just temporarily, to ease the development.
 */

//Step 1
int file_management_correction(const char *machinefile, int *num_procs, remote_proc_t **proc_array);

//Step2 
int spawn_local_procs_correction(int num_procs, remote_proc_t proc_array[], int master_port, int argc, char *argv[]);

//Step 3
int wait_for_all_io_correction(int num_procs, remote_proc_t proc_array[], int master_fd);

//Network
int socket_creation_correction(int *master_port);

#endif //__CORRECTION_H__

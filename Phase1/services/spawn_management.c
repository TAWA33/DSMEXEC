#include "common_services.h"

/* This function:
 * - launches the local processes which will execute the program through SSH
 * - setup the output redirection of child processes to dsmexec */
int spawn_local_procs(int num_procs, remote_proc_t proc_array[], int master_port, int argc, char *argv[])
{
  int ret = 0;
  pid_t local_proc_pid = 0;
  char master_hostname[MAX_STR];
  if (gethostname(master_hostname, MAX_STR) < 0) {
    perror("gethostname");
    return -1;
  }

  fprintf(stdout,"=== Listener socket port is %i\n", master_port);
  fflush(NULL); // DO NOT REMOVE OR COMMENT THIS LINE!

  for (int proc_idx = 0; proc_idx < num_procs; proc_idx++) {
    if(pipe(proc_array[proc_idx].stdout_pipe) == -1){
      perror("pipe(out_fd)");
      return -1;
    }
    if(pipe(proc_array[proc_idx].stderr_pipe) == -1){
      perror("pipe(out_fd)");
      return -1;
    }
  }
  
  for(int proc_idx = 0 ; proc_idx < num_procs ; proc_idx++){
    fprintf(stdout,"=== Launching process %i/%i on machine: %s for command: %s\n",
	    proc_idx,
	    num_procs,
	    proc_array[proc_idx].machine,
	    argv[2]);
    
    
    // Creation of local processes
    local_proc_pid = fork();
    if (0 == local_proc_pid){ // Child
      pid_t pid = getpid();

      // Closing other proc pipes
      for (int j = 0; j < num_procs; j++) {
        close(proc_array[j].stdout_pipe[0]);
        close(proc_array[j].stderr_pipe[0]);
        if (j != proc_idx) {
          close(proc_array[j].stdout_pipe[1]);
          close(proc_array[j].stderr_pipe[1]);
        }
      }

      if (dup2(proc_array[proc_idx].stdout_pipe[1], STDOUT_FILENO) == -1){ // Redirection
        perror("dup2(out_fd)");
        return -1;
      }
      if (dup2(proc_array[proc_idx].stderr_pipe[1], STDERR_FILENO) == -1){
        perror("dup2(err_fd)");
        return -1;
      }
      close(proc_array[proc_idx].stdout_pipe[1]); // Closing originals writing pipes
      close(proc_array[proc_idx].stderr_pipe[1]);

      fprintf(stdout, "Local proc %d/%d PID : %d\n", proc_idx, num_procs, pid);

      char remote_cmd[MAX_STR * 4] = {0};
      snprintf(remote_cmd, sizeof(remote_cmd),
        "DSMEXEC_RANKNUM=%d DSMEXEC_RANKID=%d DSMEXEC_HOSTNAME=%s DSMEXEC_PORTNUM=%d",
        num_procs, proc_array[proc_idx].rank, master_hostname, master_port);

      for (int i = 2; i < argc; i++) {
        strncat(remote_cmd, " ", sizeof(remote_cmd) - strlen(remote_cmd) - 1);
        strncat(remote_cmd, argv[i], sizeof(remote_cmd) - strlen(remote_cmd) - 1);
      }

      char *ssh_argv[] = {"ssh", proc_array[proc_idx].machine, remote_cmd, NULL};

      // Verification command line
      // int i = 0;
      // while (ssh_argv[i] != NULL){
      //   fprintf(stdout, "%s ", ssh_argv[i]);
      //   i++;
      // }
      // fprintf(stdout, "\n");

      execvp("ssh", ssh_argv);

      perror("execv ssh failed");
      return -1;
    } else if (local_proc_pid > 0){ // Parent loop
      proc_array[proc_idx].local_pid = local_proc_pid;

      close(proc_array[proc_idx].stdout_pipe[1]); // Closing pipes (writing)
      close(proc_array[proc_idx].stderr_pipe[1]);
      continue;
    } else {
      perror("fork");
      return -1;
    }
  }
      
  return ret;
}

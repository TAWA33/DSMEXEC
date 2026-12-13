#include "common_services.h"

#include <signal.h>
#include <sys/wait.h>

static volatile sig_atomic_t child_terminated = 0;

void sigchilg_handler(int sig){
  (void)sig;
  child_terminated = 1;
}



/* Function to handle (or setup the handle of) the terminaison of child
 * processes. At the beginning of the project, you may not see what this
 * function should do, but you will (hopefuly) realize it later during the
 * project. */
int childprocs_mgmt_setup(void)
{
  int ret = 0;
  
  fprintf(stdout,"=== Call to childprocs_mgmt_setup\n");

  struct sigaction action;
  memset(&action, 0, sizeof(struct sigaction));
  action.sa_handler = sigchilg_handler;

  sigemptyset(&action.sa_mask);

  action.sa_flags = SA_RESTART;

  if (sigaction(SIGCHLD, &action, NULL) == -1) {
    perror("sigaction(SIGCHLD)");
    return -1;
  }

  return ret;
}

int kill_zombie_procs(){
  int reaped = 0;
  int status;
  pid_t pid;

  if (!child_terminated){
    return 0;
  }
  child_terminated = 0;

  while ((pid = waitpid(-1, &status, WNOHANG)) > 0) { // WNOHANG to kill zombie procs to take PCB depending on their return code
    if (WIFSTOPPED(status)) {
      fprintf(stdout, "=== Child %d stopped by signal %d (not dead!)\n", (int)pid, WSTOPSIG(status));
      continue; // Not dead
    }
    if (WIFCONTINUED(status)) {
      fprintf(stdout, "=== Child %d continued\n", (int)pid);
      continue;
    }
    if (WIFEXITED(status)) {
      fprintf(stdout, "=== Child %d exited with code %d\n", (int)pid, WEXITSTATUS(status));
      reaped++;
    }
    else if (WIFSIGNALED(status)) {
      fprintf(stdout, "=== Child %d killed by signal %d\n", (int)pid, WTERMSIG(status));
      reaped++;
    }
  }

  return reaped; // Number of PCB released
}


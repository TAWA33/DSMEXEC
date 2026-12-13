#include "common_services.h"
#include <poll.h>


ssize_t read_full(int fd, void *buf, size_t len){
  size_t total = 0;
  char *p = buf;
  while (total < len) {
    ssize_t n = read(fd, p + total, len - total);
    if (n < 0) {
      if (errno == EINTR){
        continue;
      }
      return -1;
    }
    if (n == 0){
      return (ssize_t)total; // EOF
    }
    total += (size_t)n;
  }
  return (ssize_t)total;
}

ssize_t write_full(int fd, const void *buf, size_t len){
  size_t total = 0;
  const char *p = buf;
  while (total < len) {
    ssize_t n = write(fd, p + total, len - total);
    if (n < 0) {
      if (errno == EINTR){
        continue;
      }
      return -1;
    }
    total += (size_t)n;
  }
  return (ssize_t)total;
}

int handle_one_connection(int master_fd, int num_procs, remote_proc_t proc_array[], int* rank){
  int cfd = accept(master_fd, NULL, NULL);
  if (cfd < 0) {
    if (errno == EINTR || errno == EAGAIN){
      return -2;
    }
    perror("accept");
    return -1;
  }

  /* Number proc */
  if (read_full(cfd, rank, sizeof(*rank)) != (ssize_t)sizeof(*rank)) {
    fprintf(stderr, "=== read rank failed\n");
    close(cfd);
    return -1;
  }
  if (*rank < 0 || *rank >= num_procs) {
    fprintf(stderr, "=== invalid rank %d\n", *rank);
    close(cfd);
    return -1;
  }

  /* Size */
  size_t size = 0;
  if (read_full(cfd, &size, sizeof(size)) != (ssize_t)sizeof(size)) {
    fprintf(stderr, "=== read size failed\n");
    close(cfd);
    return -1;
  }

  /* Malloc Size */
  void *info = NULL;
  if (size > 0) {
    info = malloc(size);
    if (!info) {
      perror("malloc connect_info");
      close(cfd);
      return -1;
    }
    /* Data */
    if (read_full(cfd, info, size) != (ssize_t)size) {
      fprintf(stderr, "=== read connect_info failed\n");
      free(info);
      close(cfd);
      return -1;
    }
  }

  proc_array[*rank].connect_info = info;
  proc_array[*rank].connect_info_size = size;
  fprintf(stdout, "=== Received connect_info for rank %d (%zu bytes)\n", *rank, size);
  fflush(stdout);

  return cfd;
}

int broadcast_all(int client_fds[], int num_procs, remote_proc_t proc_array[]){
  for (int i = 0; i < num_procs; i++) {
    int cfd = client_fds[i];
    if (cfd < 0){
      continue;
    }
    for (int j = 0; j < num_procs; j++) {
      size_t size = proc_array[j].connect_info_size;
      if ((size > 0 && write_full(cfd, proc_array[j].connect_info, size) != (ssize_t)size)) {
        perror("write_full broadcast");
        return -1;
      }
    }

    fprintf(stdout, "=== Broadcasted connect_info to rank %d\n", i);
    fflush(stdout);
  }
  return 0;
}

void print_process_output(int rank, char *machine, char *pipe, char *buf, ssize_t len, int* new_line){
    for (ssize_t i = 0; i < len; i++) {
        if (*new_line) {
            fprintf(stdout, "[Proc %d : %s : %s] ", rank, machine, pipe);
            *new_line = 0;
        }
        fprintf(stdout, "%c", buf[i]);
        if (buf[i] == '\n') {
            *new_line = 1;
        }
    }
    fflush(stdout);
}



/* This function is the main loop of the program dsmexec. Once all remote
 * processes are launched, it waits for data on all file descriptors (pipes of
 * children outputs, network, signals, ...).
 * Dsmexec stays in this function until all child processes are not finished.
 */
int wait_for_all_io(int num_procs, remote_proc_t proc_array[], int master_fd)
{
  int ret = 0;

  fprintf(stdout,"=== Call to wait_for_all_io\n");
  fflush(NULL); // DO NOT REMOVE OR COMMENT THIS LINE!

  int nb_pipes = 2 * num_procs;
  int nb_fds = nb_pipes + 1; // We add also master_fd
  struct pollfd *fds = calloc(nb_fds, sizeof(struct pollfd));
  int *owner = calloc(nb_pipes, sizeof(int));
  int *is_stdout = calloc(nb_pipes, sizeof(int)); // is_stdout == 1 => POLLIN in stdout_fd else in stderr_fd
  int *client_fds = calloc(num_procs, sizeof(int));
  int *new_line = calloc(nb_pipes, sizeof(int)); // To display without cuts
  if (!fds || !owner || !is_stdout || !client_fds || !new_line){
    perror("calloc");
    free(fds); free(owner); free(is_stdout); free(client_fds); free(new_line);
    return -1;
  }

  for (int i = 0; i < num_procs; i++){
    client_fds[i] = -1;
  }
  for (int i = 0; i < nb_pipes; i++) {
      new_line[i] = 1;
  }

  int k = 0;
  for (int i = 0; i < num_procs; i++) {
    fds[k].fd = proc_array[i].stdout_pipe[0];
    fds[k].events = POLLIN;
    owner[k] = i; 
    is_stdout[k] = 1;
    k++;

    fds[k].fd = proc_array[i].stderr_pipe[0];
    fds[k].events = POLLIN;
    owner[k] = i;
    is_stdout[k] = 0;
    k++;
  }
  fds[nb_fds - 1].fd = master_fd;
  fds[nb_fds - 1].events = POLLIN;

  int alive_pipes = nb_pipes;
  int nb_received = 0; // Clients that sent their info
  int master_done = 0; // 1 if we stop listening master_fd

  while (alive_pipes > 0) {
    int r = poll(fds, nb_fds, -1);
    if (r < 0) {
      if (errno == EINTR) {
        kill_zombie_procs();
        continue;
      } 
      perror("poll");
      break;
    }
    kill_zombie_procs();

    for (int i = 0; i < nb_pipes; i++) {
      if (fds[i].fd < 0){
        continue;
      }
      if (!(fds[i].revents & (POLLIN | POLLHUP))){
        continue;
      }

      char buf[3*MAX_STR];
      ssize_t n = read(fds[i].fd, buf, sizeof(buf) - 1);
      if (n > 0) {
        print_process_output(owner[i], proc_array[owner[i]].machine, is_stdout[i] ? "stdout" : "stderr", buf, n, &new_line[i]);
      } else if (n == 0 || (n < 0 && errno != EINTR)) {
        close(fds[i].fd);
        fds[i].fd = -1;
        alive_pipes--;
      }
      
    }
    if (!master_done && (fds[nb_pipes].revents & POLLIN)) {
      int rank = -1;
      int cfd = handle_one_connection(master_fd, num_procs, proc_array, &rank);
      if (cfd >= 0) {
        client_fds[rank] = cfd;
        nb_received++;
        fprintf(stdout, "=== %d/%d clients connected\n", nb_received, num_procs);
        fflush(stdout);
        
      }
    }
    if (!master_done && nb_received == num_procs) {
      if (broadcast_all(client_fds, num_procs, proc_array) < 0) {
        fprintf(stderr, "=== broadcast failed\n");
        ret = -1;
      }
      for (int i = 0; i < num_procs; i++) {
        if (client_fds[i] >= 0){
          close(client_fds[i]);
        }
        client_fds[i] = -1;
      }
      fds[nb_pipes].fd = -1;
      master_done = 1;
    }
  }

  free(fds);
  free(owner);
  free(is_stdout);
  free(client_fds);
  free(new_line);
  kill_zombie_procs();
  
  return ret;
}


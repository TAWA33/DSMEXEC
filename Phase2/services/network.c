#include "dsm_impl.h"

/* Mettre dans ce fichier les fonctions reseau */

int socket_creation(int *port_num, int type) 
{
   int ret = 0;   

   *port_num = 6666;
   
   return ret;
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


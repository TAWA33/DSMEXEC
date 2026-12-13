#include "dsm_impl.h"

/* Mettre dans ce fichier les fonctions reseau */

int socket_creation(int *port_num, int type) 
{
  *port_num = 6666;

  int sfd = 0;
  struct addrinfo hints, *result, *rp;
  struct sockaddr_storage addr;
  socklen_t addr_len = sizeof(addr);

  memset(&hints, 0, sizeof(struct addrinfo));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;
  if (getaddrinfo(NULL, "0", &hints, &result) != 0){
    fprintf(stderr, "ERROR : getaddrinfo()");
    return -1;
  }
  for (rp = result; rp != NULL; rp = rp->ai_next) {
		sfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
		if (sfd == -1) {
			continue;
		}
    // int yes = 1;
    // setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
		if (bind(sfd, rp->ai_addr, rp->ai_addrlen) == 0) {
			break;
		}
		close(sfd);
	}
	if (rp == NULL) {
		fprintf(stderr, "Could not bind\n");
		return -1;
	}
	freeaddrinfo(result);

  if (getsockname(sfd, (struct sockaddr *)&addr, &addr_len) < 0) {
    perror("getsockname()");
    close(sfd);
    return -1;
  }

  if (addr.ss_family == AF_INET) {
    struct sockaddr_in *s = (struct sockaddr_in *)&addr;
    *port_num = ntohs(s->sin_port);
  } else if (addr.ss_family == AF_INET6) {
    struct sockaddr_in6 *s = (struct sockaddr_in6 *)&addr;
    *port_num = ntohs(s->sin6_port);
  } else {
    fprintf(stderr, "Unknown address family\n");
    close(sfd);
    return -1;
  }
  
  return sfd; 
}

int connection_2_dsmexec(char* hostname, char* dsm_port) {
	struct addrinfo hints, *result, *rp;
	int sfd;
	memset(&hints, 0, sizeof(struct addrinfo));
  
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(hostname, dsm_port, &hints, &result) != 0) {
		perror("getaddrinfo()");
		exit(EXIT_FAILURE);
	}
	for (rp = result; rp != NULL; rp = rp->ai_next) {
		sfd = socket(rp->ai_family, rp->ai_socktype,rp->ai_protocol);
		if (sfd == -1) {
			continue;
		}
		if (connect(sfd, rp->ai_addr, rp->ai_addrlen) != -1) {
			break;
		}
		close(sfd);
	}
	if (rp == NULL) {
		fprintf(stderr, "Could not connect\n");
		return -1;
	}
	freeaddrinfo(result);
	return sfd;
}

int connect_2_proc(int port_num, char* machine) {
	struct addrinfo hints, *result, *rp;
	int sfd;
	memset(&hints, 0, sizeof(struct addrinfo));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
  char port[8] = {0};
  sprintf(port, "%d", port_num);
	if (getaddrinfo(machine, port, &hints, &result) != 0) {
		perror("getaddrinfo()");
		exit(EXIT_FAILURE);
	}
	for (rp = result; rp != NULL; rp = rp->ai_next) {
		sfd = socket(rp->ai_family, rp->ai_socktype,rp->ai_protocol);
		if (sfd == -1) {
			continue;
		}
		if (connect(sfd, rp->ai_addr, rp->ai_addrlen) != -1) {
			break;
		}
		close(sfd);
	}
	if (rp == NULL) {
		fprintf(stderr, "Could not connect\n");
		return -1;
	}
	freeaddrinfo(result);
	return sfd;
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


#include "common_services.h"

/* This function creates the master socket and fills the port number in the
 * port_num parameter. Maybe its return value isn't only a success/error
 * code... */
int socket_creation(int *port_num)
{
  int sfd = 0;
  *port_num = 666; // We have not to hard code this port nb ?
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
    int yes = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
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

  if ((listen(sfd, SOMAXCONN)) != 0) {
		perror("listen()\n");
		return -1;
	}
  fprintf(stdout, "=== Created socket on port: %d\n", *port_num);
  
  return sfd; 
}

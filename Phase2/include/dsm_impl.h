#ifndef __DSM_IMPL_H__
#define __DSM_IMPL_H__

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <string.h>
#include <errno.h>
#include <string.h>
#include <assert.h>
#include <netdb.h>


//This constant can be modified
#define PAGE_NUMBER (100)

#define TOP_ADDR  (0x40000000)
#define BASE_ADDR (TOP_ADDR - (PAGE_NUMBER * PAGE_SIZE))
#define PAGE_SIZE (sysconf(_SC_PAGE_SIZE))

#define ERROR_EXIT(str){                                                \
    fprintf(stderr,"%s error @ [%s:line %i] : %s\n", str,		\
	    __FILE__, __LINE__, strerror(errno));			\
    fflush(stderr);							\
    exit(EXIT_FAILURE);}

#define DSM_REQ_UNUSED (1)
#define MAX_STR        (128) 

typedef char maxstr_t[MAX_STR];

typedef int dsm_page_owner_t;

// Feel free to add new fields if necessary
typedef struct
{ 
  dsm_page_owner_t owner;
} dsm_page_info_t;

// Feel free to add new Request types if necessary
typedef enum
{
  DSM_NO_TYPE  = DSM_REQ_UNUSED,
  DSM_REQ      = 111,
  DSM_PAGE     = 222,   
  DSM_UPDATE   = 333,
  DSM_FINALIZE = 444, 
} dsm_req_type_t;

// Feel free to add new fields if necessary
//Currently, a request is composed of:
//1- a type (DSM_REQ, DSM_PAGE, etc)
//2- the source: which process is sending the request
//   Remember that the comm thread handles the
//   various requests as the arrive an does not
//   know the identity of the sending process
//3- the page number to request.
//   This field is not always used in all requests
typedef struct
{
  dsm_req_type_t type;
  int            source;
  int            page_num;
} dsm_req_t;

//Connection information structure used in
//the exchange protocol between processes and dsmexec
struct proc_conn_info {
  int          rank;
  int          port_num;
  maxstr_t     machine; 
};
typedef struct proc_conn_info proc_conn_info_t;

//Each process possesses information about
//the others.
//Feel free to add new fields here if needed
struct dsm_proc {
  proc_conn_info_t connect_info;
  int              fd;
  int              state;
};
typedef struct dsm_proc dsm_proc_t;

//These are actually declared in dsm.c
extern int dsm_node_num;
extern int dsm_node_id;
extern dsm_page_info_t table_page[];

//internal function prototypes
int              socket_creation(int *port_num, int type);
ssize_t          write_full(int fd, const void *buf, size_t len);
ssize_t          read_full(int fd, void *buf, size_t len);
int              connection_2_dsmexec(char* hostname, char* dsm_port);
int              connect_2_proc(int port_num, char* machine); 
void            *num2address(int numpage);
int              address2num(char *addr);
void             dsm_change_info(int numpage, dsm_page_owner_t owner);
dsm_page_owner_t get_owner(int numpage);
void             dsm_map_page(int numpage);
void             dsm_reset_page(int numpage);
int              dsm_protect_page(int numpage, int prot);
int              dsm_unmap_page(int numpage);

void             request_page(int numpage, dsm_page_owner_t owner, dsm_proc_t *procs, pthread_mutex_t *io_mutex);

void             dsm_finalize(void);
#endif //__DSM_IMPL_H_

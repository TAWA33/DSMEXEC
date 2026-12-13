#include "dsm_impl.h"

/* cette fonction permet de recuperer l'adresse d'une page */
/* a partir de son numero */
 void *num2address(int numpage)
{ 
  char *pointer = (char *)(BASE_ADDR + (numpage * (PAGE_SIZE)));
  if( pointer >= (char *)TOP_ADDR ){
    fprintf(stderr,"[PROC %2i] === Address %p is out of range\n", dsm_node_id, pointer);
    return NULL;
  } else { return (void *)pointer; }
}

/* cette fonction permet de recuperer un numero de page */
/* a partir  d'une adresse  quelconque */
int address2num(char *addr)
{
  int num = (((intptr_t)(addr - BASE_ADDR))/(PAGE_SIZE));
  assert((num >= 0) && (num < PAGE_NUMBER));
  return num;
}

/* cette fonction permet de recuperer l'adresse d'une page */
/* à partir d'une adresse quelconque (dans la page)        */
/*
static char * address2pgaddr(char *addr)
{
  return  (char *)(((intptr_t) addr) & ~(PAGE_SIZE-1)); 
}
*/

void dsm_change_info(int numpage, dsm_page_owner_t owner)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  assert(owner >= 0);
  table_page[numpage].owner = owner;
}

dsm_page_owner_t get_owner(int numpage)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  return table_page[numpage].owner;
}

void dsm_map_page(int numpage)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  char *page_addr = (char *)num2address( numpage );
  void *addr =  mmap(page_addr, PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  assert(addr != MAP_FAILED);
  assert(addr == page_addr);
  return ;
}

void dsm_reset_page(int numpage)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  char *page_addr = (char *)num2address( numpage );
  void *addr = memset(page_addr,0,PAGE_SIZE);
  assert(addr == page_addr);
  return ;
}

int dsm_protect_page(int numpage , int prot)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  char *page_addr = (char *)num2address( numpage );
  int ret = mprotect(page_addr, PAGE_SIZE, prot);
  if(-1 == ret) ERROR_EXIT("mprotect");
  return ret;
}

int dsm_unmap_page(int numpage)
{
  assert((numpage >= 0) && (numpage < PAGE_NUMBER));
  char *page_addr = (char *)num2address( numpage );
  int ret = munmap(page_addr, PAGE_SIZE);
  if(-1 == ret) ERROR_EXIT("munmap");
  return ret;
}


void request_page(int numpage, dsm_page_owner_t owner, dsm_proc_t *procs, pthread_mutex_t *io_mutex){
  dsm_protect_page(numpage, PROT_READ | PROT_WRITE);

  int target = (int) owner;
  dsm_req_t req = { .type = DSM_REQ, .page_num = numpage, .source = dsm_node_id};

  while(1){
    pthread_mutex_lock(&io_mutex[target]);

    if (write_full(procs[target].fd, &req, sizeof(req)) != sizeof(req)) {
      perror("request_page/write");
      exit(EXIT_FAILURE);
    }
    dsm_req_t resp;
    do {
      if (read_full(procs[target].fd, &resp, sizeof(resp)) != sizeof(resp)) {
        perror("request_page/read");
        exit(EXIT_FAILURE);
      }
      //fprintf(stdout, "MSG TYPE:%d / SOURCE: %d / PAGE_NUM:%d\n", resp.type, resp.source, resp.page_num);
      if (resp.type == DSM_FINALIZE){
        procs[target].state = 2;
      }
    } while(resp.type == DSM_FINALIZE);

    if (resp.type == DSM_PAGE) {
      if (read_full(procs[target].fd, num2address(numpage), PAGE_SIZE) != PAGE_SIZE) {
        perror("request_page/read page");
        exit(EXIT_FAILURE);
      }
      pthread_mutex_unlock(&io_mutex[target]);
      dsm_change_info(numpage, (dsm_page_owner_t)dsm_node_id);
      return;
    }
    if (resp.type == DSM_UPDATE) {
      pthread_mutex_unlock(&io_mutex[target]);
      target = resp.source;
      continue;
    }
    pthread_mutex_unlock(&io_mutex[target]);
    fprintf(stderr, "[PROC %d] bad msg type %u\n", dsm_node_id, resp.type);
    exit(EXIT_FAILURE);
  }
}
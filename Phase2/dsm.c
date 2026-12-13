#include "dsm_impl.h"
#include <poll.h>

/* Ces deux variables sont utilisables  */
/* dans les programmes utilisateurs     */
int dsm_node_num;
int dsm_node_id;

dsm_page_info_t table_page[PAGE_NUMBER];

static dsm_proc_t *procs = NULL;
static pthread_t   comm_daemon;
pthread_mutex_t *io_mutex = NULL;

static void *dsm_comm_daemon(void *arg)
{  
  (void) arg;
  struct pollfd* fds = calloc(dsm_node_num, sizeof(struct pollfd));
  if (fds == NULL){
    fprintf(stderr, "Calloc");
    exit(EXIT_FAILURE);
  }

  for (int i = 0; i < dsm_node_num; i++) {
    if (i == dsm_node_id || procs[i].fd < 0){
      fds[i].fd = -1;
      continue;
    }
    fds[i].fd = procs[i].fd;
    fds[i].events = POLLIN;
    fds[i].revents = 0;
  }

  while (1) {
    if (poll(fds, dsm_node_num, -1) < 0) {
      if (errno == EINTR){
        continue;
      }
      perror("poll");
      break;
    }

    for (int k = 0; k < dsm_node_num; k++) {
      if (!(fds[k].revents & POLLIN)){
        continue;
      }

      if (pthread_mutex_lock(&io_mutex[k]) != 0){
        continue;
      }

      dsm_req_t msg;
      if (read_full(procs[k].fd, &msg, sizeof(msg)) != sizeof(msg)) {
        close(procs[k].fd);
        procs[k].fd = -1;
        pthread_mutex_unlock(&io_mutex[k]);
        continue;
      }

      switch (msg.type) {
      case DSM_REQ: {
        int page  = msg.page_num;
        int owner = (int)get_owner(page);
        if (owner == dsm_node_id) {
          dsm_req_t resp = {.type=DSM_PAGE, .source=dsm_node_id, .page_num=page};
          
          write_full(procs[k].fd, &resp, sizeof(resp));
          write_full(procs[k].fd, num2address(page), PAGE_SIZE);
          
          dsm_change_info(page, (dsm_page_owner_t)k);
          dsm_protect_page(page, PROT_NONE);
        } else {
          dsm_req_t resp = {.type=DSM_UPDATE, .source=owner, .page_num=page};
          write_full(procs[k].fd, &resp, sizeof(resp));
        }
        break;
      }
      case DSM_UPDATE:
        dsm_change_info(msg.page_num, (dsm_page_owner_t)msg.source);
        break;
      case DSM_PAGE:
        fprintf(stderr, "[PROC %d] unexpected DSM_PAGE from %d\n", dsm_node_id, k);
        break;
      case DSM_FINALIZE:
        procs[k].state = 2;
        break;
      default:
        fprintf(stderr, "[PROC %d] unknown type %d\n", dsm_node_id, msg.type);
        break;
      }

      pthread_mutex_unlock(&io_mutex[k]);
    }
  }
  free(fds);
  return NULL;
}

/* traitant de signal adequat */
static void segv_handler(int sig, siginfo_t *info, void *context)
{
  void  *addr = info->si_addr; /* adresse qui a provoque une erreur */
  
  if ((addr >= (void *)BASE_ADDR) && (addr < (void *)TOP_ADDR)){
    int numpage = address2num((char *)addr);
    int owner   = get_owner(numpage);
    if (owner == dsm_node_id) {
      //printf("[PROC %i] === FAULTY  ACCESS !!! \n", dsm_node_id);
      fprintf(stderr, "[PROC %d] access to own page %d but PROT_NONE\n", dsm_node_id, numpage);
      //abort();
      return;
    }
    request_page(numpage, owner, procs, io_mutex);

   } else {
    /* SIGSEGV normal : ne rien faire*/
    abort();
  }
}

/* Seules ces trois dernieres fonctions sont visibles et utilisables */
/* dans les programmes utilisateurs de la DSM                        */
char *dsm_init(void)
{   
  signal(SIGPIPE, SIG_IGN);
  /* Recuperation de la valeur des variables d'environnement */
  /* DSMEXEC_RANKNUM et DSMEXEC_RANKID */
  /* et affectation des variables dsm_node_num et dsm_node_id */

  proc_conn_info_t my_info;
  char* dsm_num_ptr = NULL;
  char* dsm_id_ptr = NULL;
  dsm_num_ptr = getenv("DSMEXEC_RANKNUM");
  dsm_id_ptr = getenv("DSMEXEC_RANKID");
  if (dsm_id_ptr == NULL || dsm_num_ptr == NULL){
    fprintf(stderr, "No match for getenv() (NUM_PROC or PROC_ID)\n");
  }
  dsm_node_num = atoi(dsm_num_ptr);
  dsm_node_id = atoi(dsm_id_ptr);
  my_info.rank = dsm_node_id;

  fprintf(stdout, "=== ENV VAR: DSMEXEC_RANKNUM=%d / DSMEXEC_RANKID=%d \n", dsm_node_num, dsm_node_id);
  
  /* Recuperation de l'adresse IP ou du nom de machine */
  /* et du numero de port . Ces informations sont aussi passees */ 
  /* sous forme de variables d'environnement */

  char* port_ptr = NULL;
  char* hostname = NULL;
  port_ptr = getenv("DSMEXEC_PORTNUM");
  hostname = getenv("DSMEXEC_HOSTNAME");
  if (port_ptr == NULL || hostname == NULL){
    fprintf(stderr, "No match for getenv() (PORT or HOSTNAME)\n");
  }

  int dsm_port = atoi(port_ptr);

  fprintf(stdout, "=== CONNECT VAR: DSMEXEC_HOSTNAME=%s / DSMEXEC_PORTNUM=%d \n", hostname, dsm_port);
  
  /* Connexion au processus dsmexec en utilisant ces deux infos */
  int dsmexec_fd = connection_2_dsmexec(hostname, port_ptr);
  if (dsmexec_fd < 0) {
    fprintf(stderr, "[PROC %d] Cannot connect to dsmexec\n", dsm_node_id);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout, "=== DSM FD=%d\n", dsmexec_fd);
  
  /* Creation de la socket d'ecoute pour etablir les connexions */
  /* avec les autres processus applicatifs utilisant la dsm */
  int listen_port;
  int type = 0;
  int listen_fd = socket_creation(&listen_port, type);
  if (listen_fd < 0) {
    fprintf(stderr, "[PROC %d] socket_creation FAILED\n", dsm_node_id);
    exit(EXIT_FAILURE);
  }
  char machine_name[MAX_STR];
  if (gethostname(machine_name, MAX_STR) < 0) {
    perror("gethostname");
    exit(EXIT_FAILURE);
  }
  strncpy(my_info.machine, machine_name, MAX_STR - 1);
  my_info.machine[MAX_STR - 1] = '\0';
  my_info.port_num = listen_port;

  fprintf(stdout, "=== LISTEN_FD=%d on PORT=%d \n", listen_fd, listen_port);
  
  /* Envoi des infos de connexion au processus dsmexec */
  /* (structure de type proc_conn_info_t) */
  /* Cette structure est opaque pour dsmexec */
  /* donc il faut : 1- envoyer le rang du processus */
  /*                2- envoyer la taille */
  /*                3- envoyer la structure proprement dite */

  size_t info_size = sizeof(my_info);
  write_full(dsmexec_fd, &dsm_node_id, sizeof(int));
  write_full(dsmexec_fd, &info_size, sizeof(size_t));
  write_full(dsmexec_fd, &my_info, info_size);
  //fprintf(stdout, "=== Write all OK\n");
  
  /* On ecoute sur la socket d'ecoute */
  if ((listen(listen_fd, SOMAXCONN)) != 0) {
		perror("listen()\n");
	}

  /* Allocation du tableau procs */
  procs = malloc(dsm_node_num * sizeof(dsm_proc_t));
  for(int proc_idx = 0; proc_idx < dsm_node_num; proc_idx++){
    procs[proc_idx].fd = -1;
    procs[proc_idx].state = 0;
  }

  io_mutex = calloc(dsm_node_num, sizeof(pthread_mutex_t));
  for (int i = 0; i < dsm_node_num; i++) {
    pthread_mutex_init(&io_mutex[i], NULL);
  }
  
  /* Recuperation des infos de connexion des autres processus */
  /* Ces informations sont envoyees par dsmexec */
  /* ce sont des structures de type proc_conn_info_t */

  for(int proc_idx = 0; proc_idx < dsm_node_num; proc_idx ++){
    fprintf(stdout, "[PROC %d]%s\n", proc_idx, procs[proc_idx].connect_info.machine);
    read_full(dsmexec_fd, &(procs[proc_idx].connect_info), sizeof(proc_conn_info_t));
    //fprintf(stdout, "[PROC %d]%s\n", proc_idx, procs[proc_idx].connect_info.machine);
  }
  fprintf(stdout, "=== Read all conn info\n");
  
  /* initialisation des connexions */ 
  /* avec les autres processus : sequence connect/accept */
  
  for(int proc_idx = dsm_node_id + 1; proc_idx < dsm_node_num; proc_idx++){
    procs[proc_idx].fd = connect_2_proc(procs[proc_idx].connect_info.port_num, procs[proc_idx].connect_info.machine);
    if (procs[proc_idx].fd < 0) {
      fprintf(stderr, "[PROC %d] connect to %d FAILED (port=%d host=%s)\n", dsm_node_id, proc_idx, procs[proc_idx].connect_info.port_num, procs[proc_idx].connect_info.machine);
      exit(EXIT_FAILURE);
    }
    if(write_full(procs[proc_idx].fd, &dsm_node_id, sizeof(int)) != sizeof(int)){
      fprintf(stderr, "[PROC %d] connect: write failed\n", dsm_node_id);
      continue;
    }
  }

  for(int proc_idx = 0; proc_idx < dsm_node_id; proc_idx++){
    struct sockaddr_in cli_addr;
    socklen_t cli_len = sizeof(cli_addr);
    int fd = accept(listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
    if (fd < 0) {
      perror("accept()");
      exit(EXIT_FAILURE);
    }
    int peer_rank;
    if (read_full(fd, &peer_rank, sizeof(int)) != sizeof(int)) {
      fprintf(stderr, "[PROC %d] accept: read peer_rank failed\n", dsm_node_id);
      close(fd);
      continue;
    }
    fprintf(stderr, "[PROC %d] accepted connection from %d\n", dsm_node_id, peer_rank);
    procs[peer_rank].fd = fd;

  }

  close(listen_fd); 

  fprintf(stdout, "=== CONNECTIONS OK\n");
  
  /* Allocation des pages en tourniquet */
  for(int idx = 0; idx < PAGE_NUMBER; idx ++){
    dsm_map_page(idx);
    if ((idx % dsm_node_num) == dsm_node_id){
      dsm_protect_page(idx, PROT_READ | PROT_WRITE);
      dsm_reset_page(idx);
    }
    else {
      dsm_protect_page(idx, PROT_NONE);
    }
    dsm_change_info(idx, idx % dsm_node_num);
  }
  
  /* mise en place du traitant de SIGSEGV */
  struct sigaction act;
  memset(&act, 0, sizeof(act));
  sigemptyset(&act.sa_mask);
  act.sa_flags     = SA_SIGINFO; 
  act.sa_sigaction = segv_handler;
  sigaction(SIGSEGV, &act, NULL);
  
  /* creation du thread de communication           */
  /* ce thread va attendre et traiter les requetes */
  /* des autres processus                          */
  pthread_create(&comm_daemon, NULL, dsm_comm_daemon, NULL);

  fflush(NULL);
  
  /* Adresse de début de la zone de mémoire partagée */
  return ((char *)BASE_ADDR);
}

void dsm_finalize(void)
{
  fflush(NULL);
  
   /* fermer proprement les connexions avec les autres processus */

  dsm_req_t fin = {.type = DSM_FINALIZE, .source = dsm_node_id, .page_num = -1};
  for (int i = 0; i < dsm_node_num; i++) {
    if (i == dsm_node_id || procs[i].fd < 0){
      continue;
    }
    pthread_mutex_lock(&io_mutex[i]);
    write_full(procs[i].fd, &fin, sizeof(fin));
    pthread_mutex_unlock(&io_mutex[i]);
  }

  for (int i = 0; i < dsm_node_num; i++) {
    if (i == dsm_node_id){
      continue;
    }
    while (procs[i].state != 2 && procs[i].fd >= 0){
      sleep(1);
    }
  }
   /* terminer *correctement* le thread de communication */
   /* pour le moment :  */
  pthread_cancel(comm_daemon);
  
  pthread_join(comm_daemon, NULL);

  for (int i = 0; i < dsm_node_num; i++) {
    if (i != dsm_node_id && procs[i].fd >= 0){
      close(procs[i].fd);
    }
    pthread_mutex_destroy(&io_mutex[i]);
  }
  free(io_mutex);
  free(procs);
  for (int i = 0; i < PAGE_NUMBER; i++){
    dsm_unmap_page(i);
  }  
  return;
}

int dsm_page_size(void)
{
  return PAGE_SIZE;
}


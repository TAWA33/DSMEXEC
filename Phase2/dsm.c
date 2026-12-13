#include "dsm_impl.h"

/* Ces deux variables sont utilisables  */
/* dans les programmes utilisateurs     */
int dsm_node_num;
int dsm_node_id;

dsm_page_info_t table_page[PAGE_NUMBER];

static dsm_proc_t *procs = NULL;
static pthread_t   comm_daemon;

static void *dsm_comm_daemon(void *arg)
{  
   while(1){
     /* a modifier */
     printf("[PROC %i] Waiting for incoming reqs \n", dsm_node_id);
     sleep(2);
   }
   return NULL;
}

/* traitant de signal adequat */
static void segv_handler(int sig, siginfo_t *info, void *context)
{
  void  *addr = info->si_addr; /* adresse qui a provoque une erreur */
  
  if ((addr >= (void *)BASE_ADDR) && (addr < (void *)TOP_ADDR)){
    /* A modifier */
    printf("[PROC %i] === FAULTY  ACCESS !!! \n", dsm_node_id);
    abort();
   } else {
    /* SIGSEGV normal : ne rien faire*/
    abort();
  }
}

/* Seules ces trois dernieres fonctions sont visibles et utilisables */
/* dans les programmes utilisateurs de la DSM                        */
char *dsm_init(void)
{   
  /* Recuperation de la valeur des variables d'environnement */
  /* DSMEXEC_RANKNUM et DSMEXEC_RANKID */
  /* et affectation des variables dsm_node_num et dsm_node_id */

  char* dsm_num_ptr = NULL;
  char* dsm_id_ptr = NULL;
  dsm_num_ptr = getenv("DSMEXEC_RANKNUM");
  dsm_id_ptr = getenv("DSMEXEC_RANKID");
  if (dsm_id_ptr == NULL || dsm_num_ptr == NULL){
    fprintf(stderr, "No match for getenv() (NUM_PROC or PROC_ID)\n");
  }
  dsm_node_num = atoi(dsm_num_ptr);
  dsm_node_id = atoi(dsm_id_ptr);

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
  
  /* Connexion au processus dsmexec en utilisant ces deux infos */
  
  /* Creation de la socket d'ecoute pour etablir les connexions */
  /* avec les autres processus applicatifs utilisant la dsm */
  
  /* Envoi des infos de connexion au processus dsmexec */
  /* (structure de type proc_conn_info_t) */
  /* Cette structure est opaque pour dsmexec */
  /* donc il faut : 1- envoyer le rang du processus */
  /*                2- envoyer la taille */
  /*                3- envoyer la structure proprement dite */  
  
  /* On ecoute sur la socket d'ecoute */

  /* Allocation du tableau procs */
  procs = NULL;
    
  /* Recuperation des infos de connexion des autres processus */
  /* Ces informations sont envoyees par dsmexec */
  /* ce sont des structures de type proc_conn_info_t */
  
  /* initialisation des connexions */ 
  /* avec les autres processus : sequence connect/accept */
  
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

   /* terminer *correctement* le thread de communication */
   /* pour le moment :  */
  pthread_cancel(comm_daemon);
  
  pthread_join(comm_daemon, NULL);
  
  return;
}

int dsm_page_size(void)
{
  return PAGE_SIZE;
}


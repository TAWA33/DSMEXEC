#include "common_services.h"


int count_lines(FILE* file){
  int nb_lines = 0;
  int c;
  int last_c = '\n';
  while((c = fgetc(file)) != EOF){
    if (c == '\n' && last_c != '\n'){
      nb_lines++;
    }
    last_c = c;
  }
  if (last_c != '\n') nb_lines++;
  return nb_lines;
}

int extract_line_machine_name(FILE* file, char* machine_name, int line_index){
  if (file == NULL){
      fprintf(stderr, "ERROR: FILE* is NULL\n");
      exit(EXIT_FAILURE);
  }
  if (line_index < 1) {
    machine_name[0] = '\0';
    return 0;
  }
  int c;
  int w;

  for (int l = 1; l < line_index; l++) { // Skip the line_index - 1 first lines
    while ((c = fgetc(file)) != EOF && c != '\n'){}
    if (c == EOF) { // not enough lines
        machine_name[0] = '\0';
        return 0;
    }
  }

  for (w = 0; w < MAX_STR - 1; w++) { // We fill the char* machine_name
    c = fgetc(file);
    if (c == EOF || c == '\n') break;
    machine_name[w] = (char) c;
  }
  machine_name[w] = '\0';

  return 1;
}

/* This function reads the content of the file with the path in machinefile and
 * fills the parameters num_procs and proc_array accordingly. */
int file_management(const char *machinefile, int *num_procs, remote_proc_t **proc_array)
{
  int ret = 0;

  fprintf(stdout,"=== Opening file: %s\n",machinefile);
  fflush(NULL); // DO NOT REMOVE OR COMMENT THIS LINE!

  FILE* file = NULL;
  file = fopen(machinefile, "r");
  if (file == NULL){
    perror("Opening file:");
    exit(EXIT_FAILURE);
  }
  int nb_lines = count_lines(file);
  ret = fseek(file, 0, SEEK_SET);

  *num_procs = nb_lines;
  *proc_array = (remote_proc_t *)calloc(*num_procs,sizeof(remote_proc_t));
  
  for(int proc_idx = 0 ; proc_idx < *num_procs ; proc_idx++){
    char machine_name[MAX_STR] = {0};
    fseek(file, 0, SEEK_SET);
    if (extract_line_machine_name(file, machine_name, proc_idx + 1) == 0) {
      fprintf(stderr, "WARNING: line %d missing\n", proc_idx + 1);
      break;
    }
    strncpy((*proc_array)[proc_idx].machine,machine_name, MAX_STR - 1);
    (*proc_array)[proc_idx].machine[MAX_STR - 1] = '\0';
    (*proc_array)[proc_idx].rank = proc_idx;
    fprintf(stdout, "Proc %d correspond to machine %s\n", proc_idx, machine_name);
  }

  fclose(file);
  return ret;
}


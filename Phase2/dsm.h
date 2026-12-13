#ifndef _DSM_H
#define _DSM_H

extern int dsm_node_id;
extern int dsm_node_num;

char *dsm_init(void);
void  dsm_finalize(void);
int   dsm_page_size(void);

#endif


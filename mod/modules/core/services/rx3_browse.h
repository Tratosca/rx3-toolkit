/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_BROWSE_H
#define RX3_BROWSE_H
#include "../api/rx3_browse_api.h"
/* The owner-taking entries behind the owner-less ones. Only the module
   runtime calls them: it registers for the module that is starting and
   releases by that module when it stops. */
struct rx3_browse_owned {
    int (*column)(const void *owner,const struct rx3_browse_column *);
    int (*marker)(const void *owner,const struct rx3_browse_marker *);
    void (*unregister_owner)(const void *owner);
};
extern const struct rx3_browse_owned rx3_browse_owned;
struct rx3_browse_metrics {
    unsigned pages,native_ms,added_ms,hits,misses,expiries,scopes,key_queries,field_queries,local_hits,local_ms,local_records;
};
void rx3_browse_get_metrics(struct rx3_browse_metrics *out);
unsigned int rx3_browse_count(void);
int rx3_browse_touch(int x,int y,int pressed);
int rx3_browse_hide_image(void *model);
int rx3_browse_draw(void *render,void *model,void (*text)(void *,void *));
void rx3_browse_caption(void *render,void *model,void (*text)(void *,void *));
#endif

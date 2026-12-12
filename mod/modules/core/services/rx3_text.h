/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_TEXT_H
#define RX3_TEXT_H
#include "../api/rx3_text_api.h"
/* The owner-taking entries behind the owner-less ones. Only the module
   runtime calls them: it registers for the module that is starting and
   releases by that module when it stops. */
struct rx3_text_owned {
    int (*claim)(const void *owner, const struct rx3_text_policy *);
    void (*release)(const void *owner);
};
extern const struct rx3_text_owned rx3_text_owned;
void rx3_text_draw_native(void *render, void *glyph,
                          void (*native_draw)(void *, void *));
#endif

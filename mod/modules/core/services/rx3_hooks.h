/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_HOOKS_H
#define RX3_HOOKS_H
#include "../api/rx3_platform.h"
/* Zero initialize. The framework owns the record and trampoline.
 * Installation/removal is serialized by the startup/shutdown thread.
 * No hot unload: callers must quiesce replacement callbacks before release.
 */
#include "../api/rx3_hook_types.h"
/* Hooks live at once, the core's and the modules' together. A host test
   keeps the shipped hooks under it with margin. */
#define RX3_HOOK_LIMIT 64u
int hook_is_installed(const struct installed_hook *);
const uint8_t *hook_original_code(unsigned long);
int detach_hook(struct installed_hook *);
int release_hook(struct installed_hook *);
void *install_hook(struct installed_hook *, unsigned long, const uint8_t[8], void *, void **);
void *install_pc_ldr_hook(struct installed_hook *, unsigned long, const uint8_t[8], void *, void **);
int uninstall_hook(struct installed_hook *);
#endif

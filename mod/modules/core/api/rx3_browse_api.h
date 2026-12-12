/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_BROWSE_API_H
#define RX3_BROWSE_API_H
#include "rx3_platform.h"
/* Metadata categories are native semantic values, not coordinates.
 * Descriptors and callbacks have process lifetime; registration and removal
 * run on the lifecycle thread. Classification runs on the database worker.
 * A single optional column and a single marker provider share the row hook. */
/* A track page the native list is about to show. db and depth name the list;
 * second is the field its second column shows. */
struct rx3_browse_page { unsigned int db,depth,second; };
/* What a column asks of a page: the field it adds, the native field the second
 * column is rewritten with (0: none), the second column's field once rewritten,
 * and whether every row needs its key. */
struct rx3_browse_fields { unsigned int field,replace,second; int need_key; };
struct rx3_browse_column {
    struct rx3_browse_fields (*page)(const struct rx3_browse_page *);
    /* Writes row `index` (0: the heading) from the native `entry` into `out`
     * and returns its size. value and native hold the fields page() asked for. */
    unsigned int (*row)(unsigned int index,uint8_t *entry,unsigned int *category,
                        unsigned int key,uint16_t value[128],uint16_t native[128],uint8_t *out);
    /* The added field and the kept native one, for the USB snapshot. Any thread. */
    void (*wanted)(unsigned int *field,unsigned int *kept);
};
/* What the native list shows: whether its last page was tracks, whether its
 * left list shows tracks now, its sort, and its first and second fields. */
struct rx3_browse_view { unsigned int track_list,track_layout,sort,primary,second; };
/* reference and key are one-based Camelot, zero when unknown. native_keys has
 * bit key-1 set for each key the stock Traffic Light accepts against it. */
struct rx3_browse_marker {
    unsigned int (*category)(unsigned int reference,unsigned int native_keys,
                             unsigned int key,unsigned int native_category);
};
/* Current local MASTER and its native Traffic Light set, zero-based Camelot.
 * key=-1 means no usable reference. Values are copied, never borrowed. */
struct rx3_harmonic_reference { int deck,key; unsigned int native_keys; };
struct rx3_browse_service {
    struct rx3_harmonic_reference (*reference)(void);
    void (*deck_key)(unsigned int deck,int source_key,int semitones);
    struct rx3_browse_view (*view)(void);
    /* The music ID of visible row `row`, 0 when there is none. */
    unsigned int (*row_id)(unsigned int row);
    /* The native list was sorted again: forget the field its second column showed. */
    void (*resorted)(void);
    /* Only from start(). The core keeps what this registers for the module
       that is starting and releases it when that module stops. */
    int (*add_column)(const struct rx3_browse_column *);
    int (*add_marker)(const struct rx3_browse_marker *);
};
extern const struct rx3_browse_service rx3_browse;
#endif

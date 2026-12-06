/* SPDX-License-Identifier: MPL-2.0 */
/* Asshole mode: an eye beside each deck title hides or shows that title. The
 * core lends the screen (rx3_screen); the native title objects, the eye and
 * the gesture are this module's own. */
#include "../core/api/rx3_module_api.h"
static const char owner[]="asshole-mode";
#include "rx3_asshole_artwork.h"
static const struct rx3_image_service *images;
static const struct rx3_screen_service *screen;
static void (*note)(const char *);
static void (*note_number)(const char *, unsigned long);
static unsigned int hidden, eye_images[4];
/* Decks whose title group must be invalidated on the next UI pass. */
static unsigned int refresh;
static int title_hidden(unsigned int deck)
{
    return deck<2u && (__atomic_load_n(&hidden,__ATOMIC_SEQ_CST)&(1u<<deck));
}
static void title_activate(unsigned int deck)
{
    if(deck<2u) __atomic_fetch_xor(&hidden,1u<<deck,__ATOMIC_SEQ_CST);
}
static unsigned int title_image(unsigned int deck,int light)
{
    return eye_images[(light?2u:0u)+(title_hidden(deck)!=0)];
}

#define TITLE_GROUP_ID 64u
#define TITLE_TEXT_ID 62u
#define TITLE_ICON_ID 61u
/* rbp 1.19: CounterInfoUpdate selects active-winscape instances 2480/2569.
   Their property-table indices are group 64, text 62, music icon 61.
   Symbol name suffixes (22/24/25) are NOT runtime object IDs. Match object identity, not
   the contents of a string or a shared icon ID (also used by BROWSE). */
static void *(*title_object)(void *,unsigned int)=(void *)0x0018dae8u;
static void (*title_refresh)(void *,unsigned int)=(void *)0x0018e1a0u;
static int (*title_shown)(void *)=(void *)0x001d1c6cu;
static void (*title_origin)(int *,int *)=(void *)0x001d46f0u;
static void *title_roots[2];
static int title_hits[2][4];
static unsigned int title_visible;
static int title_abi_checked,title_abi_supported;
static int title_adapter_supported(void)
{
    if (!title_abi_checked) {
        static const uint32_t object_guard[]={0xe2503000u,0xe92d4010u};
        static const uint32_t origin_guard[]={0xe30831d0u,0xe3403249u};
        static const uint32_t refresh_guard[]={0xe92d4070u,0xe1a04000u};
        static const uint32_t shown_guard[]={0xe590000cu,0xe12fff1eu};
        static const uint32_t fill_guard[]={0xe92d4030u,0xe24dd014u};
        static const uint32_t colour_guard[]={0xe59f3140u,0xe92d4030u};
        title_abi_supported=!memcmp((void *)0x001a245cu,fill_guard,8) &&
                  !memcmp((void *)0x001a0680u,colour_guard,8) &&
                  !memcmp((void *)title_object,object_guard,8) &&
                  !memcmp((void *)title_shown,shown_guard,8) &&
                  !memcmp((void *)title_origin,origin_guard,8) &&
                  !memcmp((void *)title_refresh,refresh_guard,8);
        title_abi_checked=1;
        if (!title_abi_supported) note("title visibility disabled: unexpected native UI ABI");
    }
    return title_abi_supported;
}
static unsigned int title_root_id(unsigned int deck) { return deck?2569u:2480u; }
static int title_deck(const void *glyph,unsigned int id)
{
    if (!title_adapter_supported()) return -1;
    for(unsigned int deck=0;deck<2u;deck++) {
        void *root=title_object(0,title_root_id(deck));
        if(root && title_object(root,id)==glyph) return (int)deck;
    }
    return -1;
}
static int title_text_hidden(const void *glyph)
{
    /* Cheap property gate before any native tree traversal. These are local
       coordinates from Obj_CTRL_COUNTER_GRP_TITLE_TEXT_TITLE_24. */
    uint16_t box[4];memcpy(box,(const uint8_t *)glyph+0x18u,8);
    if(box[0]!=135u || box[1]!=15u || box[2]!=599u || box[3]!=48u) return 0;
    int deck=title_deck(glyph,TITLE_TEXT_ID);
    return deck>=0 && title_hidden((unsigned int)deck);
}
static int title_screen_origin(const void *glyph,int *x,int *y)
{
    title_origin(x,y);
    /* Render positions are window-local. InitialOffsetPos excludes Window
       (type 0x14), whereas InitialOffsetPosABS includes its signed position
       at +0x18. Add that missing translation for screen-space touch only. */
    const uint8_t *cursor=glyph;
    for(unsigned int depth=0;cursor && depth<32u;depth++) {
        if(cursor[4]==0x14u) {
            int16_t position[2];memcpy(position,cursor+0x18u,4);
            *x+=position[0];*y+=position[1];return 1;
        }
        const uint8_t *parent;memcpy(&parent,cursor+8u,sizeof(parent));
        if(parent==cursor)break;
        cursor=parent;
    }
    return 0;
}
static int title_draw_eye(void *render,const void *glyph)
{
    uint32_t id;memcpy(&id,(const uint8_t *)glyph+0x44u,4);
    if(id!=0xbf3u) return 0;
    int deck=title_deck(glyph,TITLE_ICON_ID);
    if(deck<0) return 0;
    int ox=0,oy=0;
    int positioned=title_screen_origin(glyph,&ox,&oy);
    title_roots[deck]=title_object(0,title_root_id((unsigned int)deck));
    /* A 38 x 50 touch target in the existing title background, before text.
       Render-context translation handles both deck instances. */
    title_hits[deck][0]=ox+96;title_hits[deck][1]=oy+4;
    title_hits[deck][2]=ox+133;title_hits[deck][3]=oy+53;
    if (positioned && !(title_visible&(1u<<(unsigned int)deck))) {
        note(deck?"title eye attached: deck 2":"title eye attached: deck 1");
        note_number("title eye touch left = ", (unsigned long)title_hits[deck][0]);
        note_number("title eye touch top = ", (unsigned long)title_hits[deck][1]);
    }
    if(positioned)title_visible|=1u<<(unsigned int)deck;
    else title_visible&=~(1u<<(unsigned int)deck);
    unsigned int artwork=title_image((unsigned int)deck,images->light_active());
    if(!artwork) return 0;
    screen->draw_image(render,glyph,104,15,129,38,artwork);
    return 1;
}
static void title_refresh_pending(void)
{
    /* Most native draws have no title work. Avoid a read/modify/write
       barrier on that hot path, especially while BROWSE is scrolling. */
    if(!__atomic_load_n(&refresh,__ATOMIC_RELAXED)) return;
    unsigned int pending=__atomic_exchange_n(&refresh,0u,__ATOMIC_SEQ_CST);
    if(!pending || !title_adapter_supported()) return;
    for(unsigned int deck=0;deck<2u;deck++) if(pending&(1u<<deck)) {
        void *root=title_object(0,title_root_id(deck));
        /* Invalidate the background AND title/icon, never just overpaint text.
           Native metadata stays intact, including across a new track load. */
        if(root) title_refresh(root,TITLE_GROUP_ID);
    }
}
static int title_touch_hit(int x,int y)
{
    if(!screen->deck_view() || !title_adapter_supported()) return -1;
    for(unsigned int deck=0;deck<2u;deck++) {
        const int *box=title_hits[deck];
        if((title_visible&(1u<<deck)) && x>=box[0] && x<=box[2] &&
           y>=box[1] && y<=box[3] && title_roots[deck] &&
           title_object(0,title_root_id(deck))==title_roots[deck]) {
            void *icon=title_object(title_roots[deck],TITLE_ICON_ID);
            void *group=title_object(title_roots[deck],TITLE_GROUP_ID);
            if(icon && group && title_shown(title_roots[deck]) &&
               title_shown(group) && title_shown(icon)) return (int)deck;
        }
    }
    return -1;
}
/* The gesture the core routes here once its first press hit an eye. Sliding
   off that eye cancels it; only a release over it toggles the title. */
static int captured=-1,cancelled;
static int title_touch(int x,int y,int pressed)
{
    int hit=title_touch_hit(x,y);
    if(captured<0) {
        if(hit<0) return 0;
        captured=hit;cancelled=0;
        return 1;
    }
    if(hit!=captured) cancelled=1;
    if(!pressed) {
        if(!cancelled) {
            title_activate((unsigned int)captured);
            __atomic_fetch_or(&refresh,1u<<(unsigned int)captured,__ATOMIC_SEQ_CST);
            note_number("title hidden deck 1 = ", (unsigned long)title_hidden(0));
            note_number("title hidden deck 2 = ", (unsigned long)title_hidden(1));
        }
        captured=-1;
    }
    return 1;
}
static const struct rx3_screen_client client={
    title_refresh_pending,title_draw_eye,title_text_hidden,title_touch
};

static int register_artwork(void)
{
    for(unsigned int variant=0;variant<4u;variant++) {
        uint16_t pixels[26*24];
        unsigned int background=variant>=2u?208u:32u;
        unsigned int foreground=variant>=2u?32u:224u;
        for(unsigned int y=0;y<24;y++) for(unsigned int x=0;x<26;x++) {
            unsigned int coverage=title_eye_coverage[variant&1u][y][x];
            unsigned int c=(foreground*coverage+background*(16u-coverage)+8u)/16u;
            pixels[y*26+x]=coverage?(uint16_t)(((c>>3)<<11)|((c>>2)<<5)|(c>>3)):0xf81fu;
        }
        eye_images[variant]=images->register_bitmap(owner,0xbf3u,pixels,26u,24u);
        if(!eye_images[variant]) return 0;
    }
    return 1;
}
static int configured(void)
{
    const char *value=getenv("RX3_ASSHOLE_MODE");
    return value && value[0]=='1' && !value[1];
}
static int start(const struct rx3_services *services)
{
    screen=services->screen;images=services->images;
    note=services->log_line;note_number=services->log_number;
    if(!screen || !images || !images->register_bitmap || !images->unregister_owner ||
       !images->light_active || !note || !note_number) return 0;
    __atomic_store_n(&hidden,0u,__ATOMIC_SEQ_CST);
    captured=-1;
    if(!register_artwork() || !screen->claim(&client)) return 0;
    /* Draw both decks with the eye from the first frame. */
    __atomic_store_n(&refresh,3u,__ATOMIC_SEQ_CST);
    return 1;
}
static void stop(void)
{
    if(screen) screen->release(&client);
    __atomic_store_n(&hidden,0u,__ATOMIC_SEQ_CST);
    if(images && images->unregister_owner) images->unregister_owner(owner);
    memset(eye_images,0,sizeof(eye_images));
    screen=0;images=0;
}
const struct rx3_module rx3_asshole_module={
    RX3_MODULE_API_VERSION,sizeof(struct rx3_module),owner,configured,start,stop,
    0,0,0,0,0,0
};

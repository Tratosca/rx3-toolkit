/* SPDX-License-Identifier: MPL-2.0 */
/* The added BROWSE column, moved from the core browse service. The core keeps
 * the row hook and its metadata; this file rewrites the rows it is handed,
 * sorts by a touched header, scrolls the selected row and draws the column. */
#define SEP 0xfdd0u
#define END 0xfdd1u
/* Lib_Obj_CTRL_LIST_BROWSE property index 55, not the generated name suffix 220. */
#define COLUMN_HEADING_ID 55
struct column_choice { unsigned int field; const uint16_t *caption; };
/* The field the DJ picked, and the same choice while the column is registered. */
static struct column_choice choice;
static const struct column_choice *shown;
static struct installed_hook load_hooks[2],sort_hooks[4];
static struct rx3_browse_view list_view(void){return rx3_framework->browse->view();}
static int (*native_sort_request)(void *,unsigned,unsigned)=(void *)0x110c50u;
static int (*original_sort_validate)(void *,void *);
static int (*original_sort_select)(void *,void *,void *);
static unsigned task_sort[49];
static unsigned (*native_task)(void)=(void *)0x18a904u;
static int (*original_sort_dispatch)(void *,void *);
static void (*original_sort_keys)(unsigned,unsigned,int);
static int (*set_sort_type)(void *,unsigned,unsigned,unsigned,unsigned)=(void *)0x17bd28u;
static unsigned sort_pending,sort_capture,sort_cancelled;
static unsigned preserve_field;
static unsigned preserve_db,preserve_depth;
static int native_browse_visible(void);
static int (*browse_visible)(void)=native_browse_visible;
static int (*menu_visible)(void)=(void *)0x112e10u;
static int enqueue_sort(void);
static int (*post_sort)(void)=enqueue_sort;
static int (*get_message)(unsigned,void **,unsigned)=(void *)0x186fc4u;
static int (*free_message)(unsigned,void *)=(void *)0x187068u;
static int (*send_message)(unsigned,void *)=(void *)0x186e18u;
static unsigned (*native_time)(void)=(void *)0x187290u;
static unsigned (*active_deck)(void)=(void *)0x1341d8u;
static int (*send_sorted)(void *,void *,void *,int,const uint16_t *)=(void *)0x256030u;
static void (*rectangle)(void *,void *)=(void *)0x1d2decu;
static int (*original_load[2])(unsigned);
static unsigned int column_callbacks,caption_ready;
static uint32_t caption_model[21];
static void *caption_object;
static const void *root_pointer=(void *)0x02684700u;
static void *(*object_by_id)(void *,int)=(void *)0x0018dae8u;
static void (*refresh_object)(void *,int)=(void *)0x0018e1a0u;
static unsigned w32(const void *p){unsigned v;memcpy(&v,p,4);return v;}
/* BrowseUiIf::GetDisplayState uses primary 3 for the browser. The similarly
 * named CmnInfo BrowseWindow flag is zero in the full-screen USB browser. */
static int native_browse_visible(void)
{
    void *view=(void *)(unsigned long)w32((void *)0x0114c2d0u);
    return view && w32((uint8_t *)view+4)==3;
}
/* Native categories that name a track field, as the core's row pass reads them. */
static int track_field(unsigned k)
{
    switch(k&255u) {
    case 4:case 0x5a:case 0x5d:case 0x5b:case 0x5c:case 0xc:case 0x2f:
    case 0x60:case 0x31:case 0x61:case 0x65:case 0x66:case 0x68:case 0x69:
    case 0x6b:case 0x6c:case 0x6e:case 0x6f:case 0x47:case 0x48:case 0x49:
    case 0x74:case 0x76:return 1;
    default:return 0;
    }
}
static unsigned h16(const void *p){uint16_t v;memcpy(&v,p,2);return v;}
static void put16(void *p,unsigned v){uint16_t h=(uint16_t)v;memcpy(p,&h,2);}
static unsigned column_copy(uint16_t *out,const uint16_t *in,unsigned max)
{
    unsigned n=0;if(in)while(n<max && in[n]){out[n]=in[n];n++;}
    if(n && out[n-1]>=0xd800 && out[n-1]<=0xdbff)n--;
    out[n]=0;return n;
}
static void column_key(unsigned key,uint16_t *out)
{
    unsigned n=0;if(key>=1 && key<=24) {
        unsigned number=(key+1)/2;
        if(number>=10)out[n++]='1';
        out[n++]=(uint16_t)('0'+number%10);out[n++]=(key&1)?'A':'B';
    }
    out[n]=0;
}
/* Extension travels inside each native row, so queued updates, scrolling and
 * duplicate artist names cannot associate a value with the wrong track.
 * Only this renderer interprets the noncharacter-delimited suffix. */
static unsigned append(uint8_t *dest,const uint8_t *entry,const uint16_t *value)
{
    unsigned len=h16(entry+20),extra=0;
    while(extra<127 && value[extra])extra++;
    unsigned prefix=len,room=255u-extra-3u;
    if(prefix>room)prefix=room;
    const uint16_t *text=(const void *)(entry+22);
    if(prefix && text[prefix-1]>=0xd800 && text[prefix-1]<=0xdbff)prefix--;
    memcpy(dest,entry,22+prefix*2);
    if(prefix<len && prefix)put16(dest+22+(prefix-1)*2,0x2026);
    unsigned n=prefix;
    put16(dest+22+n++*2,SEP);
    memcpy(dest+22+n*2,value,extra*2);n+=extra;
    put16(dest+22+n++*2,END);put16(dest+22+n++*2,SEP);
    put16(dest+20,n);return 22+n*2;
}
static uint8_t *replace_row_field(uint8_t *entry,uint8_t replacement[532],
                                 const uint16_t *value,unsigned field,unsigned row,
                                 unsigned *category)
{
    /* Header kind 98 is also the native filter-applied state. */
    if(!row)return entry;
    unsigned length=0;while(length<127 && value[length])length++;
    memcpy(replacement,entry,22);put16(replacement+20,length);
    memcpy(replacement+22,value,length*2);
    if(*category!=52)*category=field;
    return replacement;
}
/* A Rating third column already shows the stars the native column switches to
 * when sorted by rating, and a preserved BPM drops the key. In both cases the
 * native column shows BPM and key instead, as it does unsorted. */
static int native_bpm_key(const struct column_choice *shown,unsigned second,unsigned preserved)
{
    return shown && shown->field==10 && (second==10 || (preserved && second==13));
}
static void bpm_key_text(uint16_t value[128],unsigned key)
{
    static const uint16_t unit[]={' ','b','p','m',0},dash[]={' ','-',' ',0};
    unsigned n=0;while(n<127 && value[n])n++;
    if(!n)return;
    n+=column_copy(value+n,unit,127-n);
    if(key>=1 && key<=24 && n<120){n+=column_copy(value+n,dash,127-n);column_key(key,value+n);}
}
/* Only the on-screen list actions are intercepted; physical LOAD keys call
 * UiKey_Load1/2 directly. Never leave an invisible load action under metadata. */
static int list_load(unsigned deck,unsigned event)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    int result=__atomic_load_n(&shown,__ATOMIC_SEQ_CST)?0:original_load[deck](event);
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    return result;
}
static int list_load1(unsigned event){return list_load(0,event);}
static int list_load2(unsigned event){return list_load(1,event);}
static int install_load_hooks(void)
{
    static const uint8_t guard[8]={0x10,0x40,0x2d,0xe9,0x00,0x40,0xa0,0xe1};
    original_load[0]=(void *)rx3_framework->hook(&load_hooks[0],0x11d9b0u,guard,(void *)list_load1, (void **)&original_load[0]);
    if(original_load[0])original_load[1]=(void *)rx3_framework->hook(&load_hooks[1],0x11d83cu,guard,(void *)list_load2, (void **)&original_load[1]);
    return original_load[0] && original_load[1];
}
/* Native sort IDs differ from metadata categories. Default/title sorts use
 * 1, artist 2, BPM 4, duration 8 and key 12. Direction is supplied separately to the native comparator. */
static unsigned sort_for_field(unsigned field)
{
    if(track_field(field))return 1;
    switch(field&255u) {
    case 7:return 2;case 2:return 3;case 13:return 4;case 10:return 5;
    case 6:return 6;case 35:return 7;case 11:return 8;case 41:return 9;
    case 14:return 10;case 40:return 11;case 15:return 12;case 16:return 13;
    default:return 0;
    }
}
/* Touch posts a private command; the native worker owns sequence numbers and
 * wait state. Only our pending request gets a reserved selector. Database work
 * stays on the database task, through its normal request/response transport. */
/* Native Ui_Event -> BrowseComm envelope. The renderer's touch callback is
 * not BrowseKeyProcessing: MenuEnter() only stages a command for that caller.
 * Allocate from the native pool and transfer ownership to the native mailbox,
 * identifying this input as a UI event just like SendMessage_ToBrowseComm. */
static int enqueue_sort(void)
{
    unsigned pool=w32((void *)0x03268be0u);uint32_t *msg=0;
    if(get_message(pool,(void **)&msg,0x1808u) || !msg)return 0;
    memset(msg,0,0x70);
    msg[1]=w32((void *)0x0042dcb8u);msg[2]=0x32c9;
    msg[4]=w32((void *)0x03268b20u);msg[6]=pool;msg[8]=0x70;
    msg[9]=0x10fe;msg[10]=0x52583353u;
    msg[0x1a]=active_deck()==2;msg[0x1b]=native_time();
    if(send_message(w32((void *)0x03267230u),msg)) {free_message(pool,msg);return 0;}
    return 1;
}
static int sort_validate(void *context,void *message)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    unsigned pending=__atomic_load_n(&sort_pending,__ATOMIC_SEQ_CST);
    int result=original_sort_validate(context,message);
    if(pending && w32((uint8_t *)message+0x24)==0x10feu &&
       w32((uint8_t *)message+0x28)==0x52583353u) {
        if(!result || !shown || !list_view().track_list || !list_view().track_layout || !browse_visible() || menu_visible() ||
           native_sort_request(context,0x7e00u|pending,w32((uint8_t *)message+0x68)))
            __atomic_store_n(&sort_pending,0u,__ATOMIC_SEQ_CST);
        /* Consume this command before native MENU_ENTER checks its menu-only
         * cursor. Its normal DB response will update the browser. */
        result=0;
    }
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);return result;
}
static int sort_select(void *context,void *response,void *request)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    unsigned item=h16((uint8_t *)request+0x78);int result;
    if((item&0xff00u)!=0x7e00u){preserve_field=0;rx3_framework->browse->resorted();result=original_sort_select(context,response,request);}
    else {
        unsigned code=item&255u;
        uint8_t *ctx=context;unsigned index=w32(ctx+4);
        if(shown && list_view().track_list && index<=4 && code==sort_pending) {
            static const uint16_t empty[]={0};
            preserve_field=list_view().second;
            preserve_db=w32(ctx+(index+0x1bceu)*4u+4u);
            preserve_depth=preserve_db?w32((uint8_t *)(unsigned long)preserve_db+4):0;
            ctx[0x15]=1;
            unsigned native_code=0x4000u|(code&127u)|((code&128u)?0x8000u:0u);
            result=send_sorted(context,response,request,(int)native_code,empty);
        } else result=0;
        __atomic_store_n(&sort_pending,0u,__ATOMIC_SEQ_CST);
    }
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);return result;
}
/* The native dispatcher narrows the sort to a signed byte. Retain our full
 * request only for the synchronous call on its native task (IDs 1..48). The
 * native cache still compares the complete request, including direction. */
static int sort_dispatch(void *context,void *message)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    unsigned task=native_task(),saved=0;
    if(task && task<49) {
        void *request=(void *)(unsigned long)w32((uint8_t *)message+0x1c);
        saved=task_sort[task];task_sort[task]=request?w32((uint8_t *)request+0x18):0;
    }
    int result=original_sort_dispatch(context,message);
    if(task && task<49)task_sort[task]=saved;
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);return result;
}
/* Reserved bits belong only to requests from this service. Native record
 * extraction masks them; the comparator explicitly receives direction bit 7. */
static void sort_keys(unsigned node,unsigned code,int grouped)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    unsigned task=native_task();
    if(task && task<49 && (task_sort[task]&0x4000u) && (task_sort[task]&127u)==code)code=task_sort[task];
    if(!(code&0x4000u))original_sort_keys(node,code,grouped);
    else {
        unsigned base=code&127u,kind;
        switch(base) {
        case 2:case 3:case 6:case 7:case 9:case 10:case 11:case 12:kind=2;break;
        case 4:case 5:case 8:case 13:case 15:case 16:case 17:kind=4;break;
        default:kind=1;break;
        }
        unsigned flags=kind|((code&0x8000u)?0x80u:0u)|(grouped==1?0x40u:0u);
        set_sort_type((void *)0x032c682cu,node,flags,kind==1?3u:1u,kind==1?0u:3u);
    }
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
}
static int install_sort_hooks(void)
{
    static const struct {unsigned address,a,b;} guards[]={
        {0x18a904,0xe92d4008,0xebfa1021},{0x17bd28,0xe92d41f0,0xe302596c},{0x186fc4,0xe92d40f0,0xe24dd00c},
        {0x187068,0xe3500000,0x012fff1e},{0x186e18,0xeaffde69,0xeaffded6},
        {0x187290,0xe52de004,0xe24dd00c},{0x1341d8,0xe30c3a08,0xe3403114},{0xd07d8,0xe2800004,0xe12fff1e},
        {0x112e10,0xe30f38b8,0xe3403326},{0x256030,0xe92d4ff0,0xe1a09002},
        {0x1d2dec,0xe1d131b0,0xe92d4ff0},{0x110c50,0xe92d4070,0xe24dd010}};
    for(unsigned i=0;i<sizeof(guards)/sizeof(*guards);i++)
        if(memcmp(rx3_framework->stock_code(guards[i].address),&guards[i].a,8))return 0;
    static const uint8_t req_guard[]={0x38,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};
    static const uint8_t sel_guard[]={0xf0,0x4f,0x2d,0xe9,0xc8,0x8f,0x06,0xe3};
    original_sort_select=(void *)rx3_framework->hook(&sort_hooks[1],0x2596ccu,sel_guard,(void *)sort_select, (void **)&original_sort_select);
    if(original_sort_select)original_sort_validate=(void *)rx3_framework->hook(&sort_hooks[0],0x104edcu,req_guard,(void *)sort_validate, (void **)&original_sort_validate);
    static const uint8_t key_guard[]={0x01,0x10,0x41,0xe2,0x30,0x40,0x2d,0xe9};
    if(original_sort_validate)original_sort_keys=(void *)rx3_framework->hook(&sort_hooks[2],0x171780u,key_guard,(void *)sort_keys, (void **)&original_sort_keys);
    static const uint8_t dispatch_guard[]={0xf0,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};
    if(original_sort_keys)original_sort_dispatch=(void *)rx3_framework->hook(&sort_hooks[3],0x153530u,dispatch_guard,(void *)sort_dispatch, (void **)&original_sort_dispatch);
    return original_sort_validate && original_sort_select && original_sort_keys && original_sort_dispatch;
}
static unsigned header_at(int x,int y)
{
    if(y<50 || y>=100 || x<434 || x>=1280)return 0;
    return x<855?1u:x<1118?2u:3u;
}
/* The screen asks only on a gesture's first press, then for every event of a
 * gesture this captured. */
static int column_touch(int x,int y,int pressed)
{
    unsigned cell=header_at(x,y);
    int began=pressed;
    int active=shown && list_view().track_list && list_view().track_layout && browse_visible() && !menu_visible();
    if(sort_capture) {
        if(!active || cell!=sort_capture)sort_cancelled=1;
        if(!pressed) {
            unsigned target=sort_capture;sort_capture=0;
            if(!sort_cancelled && !sort_pending) {
                struct rx3_browse_view view=list_view();
                unsigned field=target==3?shown->field:target==1?view.primary:view.second;
                unsigned code=sort_for_field(field);
                if(code) {
                    if((view.sort&127u)==code)code=view.sort^128u;
                    __atomic_store_n(&sort_pending,code,__ATOMIC_SEQ_CST);if(!post_sort())sort_pending=0;
                }
            }
        }
        return 1;
    }
    if(active && cell && began) {sort_capture=cell;sort_cancelled=0;return 1;}
    return 0;
}
/* Use the two native Browse scrolling surfaces and their UI timers. No
 * animation thread, font renderer or separate scrolling engine is introduced. */
static struct installed_hook scroll_hooks[3];
static void (*original_scroll_prepare)(unsigned,unsigned);
static void (*original_scroll_start)(const uint16_t *,void *,unsigned);
static void (*original_scroll_run)(unsigned);
static void (*scroll_timer)(unsigned,unsigned,unsigned)=(void *)0x18e260u;
static void (*scroll_kill)(unsigned,unsigned)=(void *)0x18e2a0u;
static int (*scroll_destroy)(void *)=(void *)0x18e730u;
static void (*scroll_show)(void *,unsigned)=(void *)0x1cec2cu;
static uint8_t *scroll_state=(void *)0x02684610u;
static uint8_t *scroll_strings=(void *)0x0551abcau;
static const uint8_t *scroll_ids=(void *)0x004c97b8u;
static uint16_t scroll_text[2][256];
static unsigned scroll_owned[2],scroll_phase[2],scroll_seen[2],scroll_row[2];
enum { SCROLL_STEP_MS=60, SCROLL_TAIL_PX=24 };
static const void *scroll_selection=(void *)0x05b528ecu;
static void put_word(void *p,unsigned value){memcpy(p,&value,4);}
static void scroll_prepare(unsigned lane,unsigned row)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    if(lane>1 || row>11 || !shown || !list_view().track_layout) {
        if(lane<2){scroll_owned[lane]=0;scroll_phase[lane]=0;}
        original_scroll_prepare(lane,row);
    } else {
        uint8_t *state=scroll_state+lane*0x74;
        uint16_t *source=(void *)(scroll_strings+lane*0x1ce4+(row+1)*0x238);
        uint16_t saved[256];memcpy(saved,source,sizeof(saved));
        unsigned n=0;while(n<255 && saved[n] && saved[n]!=SEP)n++;
        memcpy(scroll_text[lane],saved,n*2);scroll_text[lane][n]=0;
        void *root=(void *)(unsigned long)w32(root_pointer);
        void *glyph=root?object_by_id(root,(int)(int16_t)h16(scroll_ids+0x100+(row+lane*12)*2)):0;
        unsigned right=glyph?h16((uint8_t *)glyph+0x1c):0;
        /* The native right lane sees only its own text and actual width;
         * our in-row metadata transport never reaches the scroll surface. */
        if(lane==1 && glyph)put16((uint8_t *)glyph+0x1c,1110);
        memcpy(source,scroll_text[lane],(n+1)*2);
        original_scroll_prepare(lane,row);
        memcpy(source,saved,sizeof(saved));
        if(lane==1 && glyph)put16((uint8_t *)glyph+0x1c,right);
        put_word(state+0x20,(unsigned)(unsigned long)scroll_text[lane]);
        scroll_owned[lane]=1;scroll_phase[lane]=0;
        unsigned timer=w32(state+0x38);
        if(timer){scroll_kill(0x82a,timer);scroll_timer(0x82a,timer,2000);}
    }
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
}
static void scroll_start(const uint16_t *text,void *glyph,unsigned lane)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    original_scroll_start(text,glyph,lane);
    if(lane<2 && shown && scroll_owned[lane]) {
        unsigned timer=w32(scroll_state+lane*0x74+0x10);
        scroll_kill(0x82a,timer);scroll_timer(0x82a,timer,SCROLL_STEP_MS);
    }
    if(lane==1 && shown && scroll_owned[1]) {
        /* Keep the added field visible. The ordinary renderer omits only the
         * prefix while the native surface paints that part of the row. */
        scroll_show(glyph,1);
    }
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
}
/* Move the native repeated copy outside the viewport while it paints.
 * Keep its real measured width intact between calls. */
static void scroll_native_frame(unsigned lane,uint8_t *state,unsigned width,unsigned viewport)
{
    put_word(state+0x48,width+viewport+SCROLL_TAIL_PX);
    original_scroll_run(lane);
    put_word(state+0x48,width);
}
static void scroll_run(unsigned lane)
{
    __atomic_add_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
    if(lane<2 && shown && scroll_owned[lane]) {
        uint8_t *state=scroll_state+lane*0x74;
        unsigned width=w32(state+0x48),viewport=w32(state+0x2c),timer=w32(state+0x10);
        if(w32(state+0x24) && width>viewport) {
            int offset=(int)w32(state+0x58);unsigned end=width+SCROLL_TAIL_PX;
            if(scroll_phase[lane]==1) {
                /* Native run advances by three pixels. Draw the start again,
                 * then pause this same native timer for two seconds. */
                put_word(state+0x58,3);put_word(state+0x64,0);
                scroll_native_frame(lane,state,width,viewport);scroll_phase[lane]=2;
                scroll_kill(0x82a,timer);scroll_timer(0x82a,timer,2000);
                __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);return;
            }
            if(scroll_phase[lane]==2) {
                scroll_phase[lane]=0;scroll_kill(0x82a,timer);scroll_timer(0x82a,timer,SCROLL_STEP_MS);
            }
            if(offset<=0 && (unsigned)(-offset)+3>=end) {
                put_word(state+0x58,(unsigned)(3-(int)end));scroll_phase[lane]=1;
            }
            scroll_native_frame(lane,state,width,viewport);
            __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);return;
        }
    }
    original_scroll_run(lane);
    __atomic_sub_fetch(&column_callbacks,1u,__ATOMIC_SEQ_CST);
}
/* Stock scroll eligibility was computed before the added column narrowed the
 * text. Reuse its setup for the selected native glyph after layout is final. */
static void scroll_observe(void *model)
{
    if(!shown || !list_view().track_layout || !browse_visible() || menu_visible())return;
    unsigned row=w32(scroll_selection);if(row>=12)return;
    void *root=(void *)(unsigned long)w32(root_pointer);if(!root)return;
    unsigned id=rx3_framework->browse->row_id(row);
    for(unsigned lane=0;lane<2;lane++) {
        int glyph_id=(int)(int16_t)h16(scroll_ids+0x100+(row+lane*12)*2);
        if(model!=object_by_id(root,glyph_id))continue;
        if(scroll_seen[lane]==id && scroll_row[lane]==row && scroll_owned[lane])return;
        uint8_t *state=scroll_state+lane*0x74;
        if(scroll_owned[lane]) {
            scroll_kill(0x82a,w32(state+8));scroll_kill(0x82a,w32(state+0x10));
            if(w32(state+0x24))scroll_destroy(state+0x24);
            scroll_show((void *)(unsigned long)w32(state+0x1c),1);
            int old_id=(int)(int16_t)h16(scroll_ids+0x100+(scroll_row[lane]+lane*12)*2);
            refresh_object(root,old_id);
        }
        scroll_seen[lane]=id;scroll_row[lane]=row;scroll_prepare(lane,row);return;
    }
}
/* Hand both native scroll surfaces back once the hooks are detached. */
static void release_scroll(void)
{
    for(unsigned lane=0;lane<2;lane++)if(scroll_owned[lane]) {
        uint8_t *state=scroll_state+lane*0x74;
        scroll_kill(0x82a,w32(state+8));scroll_kill(0x82a,w32(state+0x10));
        scroll_destroy(state+0x24);
        scroll_show((void *)(unsigned long)w32(state+0x1c),1);
        put_word(state+0x38,0);put_word(state+0x3c,0);
        scroll_owned[lane]=scroll_phase[lane]=0;
    }
}
static int install_scroll_hooks(void)
{
    static const struct {unsigned address,a,b;} guards[]={
        {0x18e260,0xe92d4070,0xe24dd008},{0x18e2a0,0xe92d4070,0xe1a04001},
        {0x18e730,0xe92d4010,0xe1a04000},{0x1cec2c,0xe3500000,0x0a00000a}};
    for(unsigned i=0;i<sizeof(guards)/sizeof(*guards);i++)
        if(memcmp(rx3_framework->stock_code(guards[i].address),&guards[i].a,8))return 0;
    static const uint8_t prep[]={0x80,0x30,0x80,0xe0,0xb0,0x22,0x9f,0xe5};
    static const uint8_t start[]={0xf0,0x4f,0x2d,0xe9,0x74,0xa0,0xa0,0xe3};
    static const uint8_t run[]={0xf0,0x4f,0x2d,0xe9,0x74,0x40,0xa0,0xe3};
    original_scroll_prepare=(void *)rx3_framework->hook(&scroll_hooks[0],0x2995c8u,prep,(void *)scroll_prepare, (void **)&original_scroll_prepare);
    if(original_scroll_prepare)original_scroll_start=(void *)rx3_framework->hook(&scroll_hooks[1],0x2955d8u,start,(void *)scroll_start, (void **)&original_scroll_start);
    if(original_scroll_start)original_scroll_run=(void *)rx3_framework->hook(&scroll_hooks[2],0x29992cu,run,(void *)scroll_run, (void **)&original_scroll_run);
    return original_scroll_run!=0;
}
/* Native glyph ABI: rect at 0x18, UTF-16 at 0x34, length byte at 0x38.
 * Keep the native font, colour, alignment and window ancestry. */
static int column_draw_text(void *render,void *model,void (*text)(void *,void *))
{
    const struct column_choice *selected=__atomic_load_n(&shown,__ATOMIC_SEQ_CST);
    if(selected)scroll_observe(model);
    uint8_t *m=model;
    unsigned left=h16(m+0x18),right=h16(m+0x1c);
    const uint16_t *s=(void *)(unsigned long)w32(m+0x34);
    unsigned n=m[0x38],split=0;
    if(!s || !n)return 0;
    if(n==255){n=0;while(n<255 && s[n])n++;}
    if(n<3 || s[n-2]!=END || s[n-1]!=SEP)return 0;
    while(split<n-2 && s[split]!=SEP)split++;
    if(split>=n-2)return 0;
    unsigned extra=n-split-3u;
    if(extra>127)return 0;
    uint32_t clone[21];memcpy(clone,model,sizeof(clone));
    uint8_t *c=(void *)clone;
    if(right<=left+24)return 0;
    /* The selected row normally ends at LOAD 1. Reclaim the same right edge
     * as unselected rows now that the touch actions are disabled. */
    if(selected && right==1020)right=1258;
    unsigned edge=right-140;
    uint16_t prefix[256]={0},value[128]={0};
    memcpy(prefix,s,split*2);memcpy(value,s+split+1,extra*2);
    uint32_t ptr=(uint32_t)(unsigned long)prefix;
    memcpy(c+0x34,&ptr,4);c[0x38]=(uint8_t)split;
    put16(c+0x1c,edge-8);
    int native_prefix=selected && scroll_owned[1] && w32(scroll_state+0x74+0x24) &&
        (void *)(unsigned long)w32(scroll_state+0x74+0x1c)==model;
    if(!native_prefix)text(render,c);
    memcpy(clone,model,sizeof(clone));
    ptr=(uint32_t)(unsigned long)value;memcpy(c+0x34,&ptr,4);c[0x38]=(uint8_t)extra;
    put16(c+0x18,edge+8);put16(c+0x1c,right);c[0x3c]=(uint8_t)(c[0x3c]%3);
    text(render,c);
    if(selected && !caption_ready) {
        void *root=(void *)(unsigned long)w32(root_pointer);
        if(root) {
            caption_object=object_by_id(root,COLUMN_HEADING_ID);
            if(caption_object) {
                memcpy(caption_model,model,sizeof(caption_model));caption_ready=1;
                refresh_object(root,COLUMN_HEADING_ID);
            }
        }
    }
    return 1;
}

/* Headings are native images in a different render context from scrolling
 * rows. Draw after that image using its own window and rectangle, and a real
 * row font. The first row schedules this single refresh once its font exists. */
static void column_caption(void *render,const void *image,void (*text)(void *,void *))
{
    void *model=(void *)image;
    const struct column_choice *c=__atomic_load_n(&shown,__ATOMIC_SEQ_CST);
    struct rx3_browse_view view=list_view();
    if(!c || !caption_ready || !view.track_list )return;
    void *root=(void *)(unsigned long)w32(root_pointer);
    int primary=root && model==object_by_id(root,64);
    if(model!=caption_object && !primary)return;
    if(!list_view().track_layout)return;
    uint32_t clone[21];memcpy(clone,caption_model,sizeof(clone));
    uint8_t *m=(void *)clone,*source=model;
    memcpy(m+8,source+8,12);memcpy(m+0x18,source+0x18,8);
    uint16_t label[128]={0};unsigned n=column_copy(label,c->caption,127);
    uint32_t ptr=(uint32_t)(unsigned long)label,color=0,fill=0;
    memcpy(m+0x34,&ptr,4);m[0x38]=(uint8_t)n;m[0x3c]=1;
    put16(m+0x18,1126);put16(m+0x1c,1258);
    unsigned center=(h16(source+0x1a)+h16(source+0x1e))/2;
    put16(m+0x1a,center>20?center-20:0);put16(m+0x1e,center+20);
    /* Browse text uses the native neutral style ALL_COLOR_LIST_TEXT[0]. */
    memcpy(m+0x28,&color,4);memcpy(m+0x40,&fill,4);
    if(!primary)text(render,m);
    unsigned active=view.sort&127u;
    unsigned first=sort_for_field(view.primary),second=sort_for_field(view.second);
    unsigned x=0;
    if(primary && active==first)x=828;
    if(!primary && active==second)x=1092;
    if(!primary && active==sort_for_field(c->field))x=1244;
    if(x && active) {
        uint32_t shape[21];memcpy(shape,model,sizeof(shape));uint8_t *r=(void *)shape;
        unsigned white=0xffffffffu;memcpy(r+0x28,&white,4);r[0x31]=1;r[0x24]=1;
        for(unsigned line=0;line<6;line++) {
            unsigned y=center-3+((view.sort&128u)?5-line:line);
            put16(r+0x18,x+5-line);put16(r+0x1c,x+6+line);
            put16(r+0x1a,y);put16(r+0x1e,y+1);rectangle(render,r);
        }
    }
}

/* Property IDs 8/9 belong to the two floating Browse LOAD images. Restrict by
 * object identity, not shared image IDs: track-info and other screens survive. */
static int column_hide_image(const void *model)
{
    if(!__atomic_load_n(&shown,__ATOMIC_SEQ_CST))return 0;
    void *root=(void *)(unsigned long)w32(root_pointer);
    return root && (model==object_by_id(root,8) || model==object_by_id(root,9));
}


/* The row pass, on the database worker: one page, then each of its rows. */
static unsigned page_bpm_key,page_replace;
static struct rx3_browse_fields column_page(const struct rx3_browse_page *page)
{
    if(preserve_field && (preserve_db!=page->db || preserve_depth!=page->depth))preserve_field=0;
    unsigned second=preserve_field?preserve_field:page->second;
    page_bpm_key=(unsigned)native_bpm_key(&choice,second,preserve_field);
    /* The field the native column is rewritten with, if any. */
    page_replace=page_bpm_key?13u:preserve_field;
    if(page_bpm_key)second=13;
    struct rx3_browse_fields fields={choice.field,page_replace,second,
        page_bpm_key || choice.field==15 || page_replace==15};
    return fields;
}
static unsigned column_row(unsigned i,uint8_t *entry,unsigned *category,unsigned key,
                           uint16_t value[128],uint16_t native_value[128],uint8_t *out)
{
    if(i) {
        if(page_bpm_key)bpm_key_text(native_value,key);
        if(!value[0]){value[0]=0x2014;value[1]=0;}
    } else column_copy(value,choice.caption,127);
    uint8_t replacement[532];
    if(page_replace) {
        if(!i && page_bpm_key) {
            /* Heading only: its category is also the native filter state. */
            static const uint16_t heading[]={'B','P','M',0};unsigned keep=*category;
            entry=replace_row_field(entry,replacement,heading,13,1,&keep);
        } else entry=replace_row_field(entry,replacement,native_value,page_replace,i,category);
    }
    return append(out,entry,value);
}
static void column_wanted(unsigned *field,unsigned *kept)
{
    *field=choice.field;*kept=__atomic_load_n(&preserve_field,__ATOMIC_SEQ_CST);
}
static const struct rx3_browse_column column_rows={column_page,column_row,column_wanted};
static const struct rx3_screen_client column_screen={
    .touch=column_touch,.hide_image=column_hide_image,
    .after_image=column_caption,.draw_text=column_draw_text};
static int column_start(void)
{
    if(!install_load_hooks() || !install_sort_hooks() || !install_scroll_hooks() ||
       !rx3_framework->browse->add_column(&column_rows))return 0;
    __atomic_store_n(&shown,&choice,__ATOMIC_SEQ_CST);
    return rx3_framework->screen->claim(&column_screen);
}
/* The core has detached the hooks and released the rows and the screen. */
static void column_stop(void)
{
    __atomic_store_n(&shown,0,__ATOMIC_SEQ_CST);
    rx3_wait_idle(&column_callbacks);
    release_scroll();
    sort_pending=0;sort_capture=0;preserve_field=0;
}

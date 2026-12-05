# SPDX-License-Identifier: MPL-2.0
"""Failure injection and deterministic interleavings from the runtime audit."""
import pathlib
import socket
import subprocess
import tempfile
import threading
import unittest

from tests import test_framework as harness
from tests.test_runtime_transitions import function

ROOT = pathlib.Path(__file__).resolve().parents[1]
MODULES = ROOT / 'mod/modules'


class AuditRegressions(unittest.TestCase):
    run_units = harness.FrameworkTests.run_units

    def test_original_is_published_before_the_detour_goes_live(self):
        # The replacement calls through its original pointer; a thread reaching
        # the detour before that pointer is set would jump to zero.
        patch = (MODULES / 'core/firmware/rx3_patch.c').read_text()
        writer = 'int write_code(' + patch.split('int write_code(', 1)[1]
        self.run_units(r'''
#include "core/services/rx3_hooks.h"
#include "core/firmware/rx3_patch.h"
static uint32_t arena[1024];
static void *original,*seen_at_patch;
static unsigned fail_code;
void *mmap(void *a,size_t n,int p,int f,int d,off_t o) {
 (void)a;(void)n;(void)p;(void)f;(void)d;(void)o;return arena;
}
int munmap(void *p,size_t n){(void)p;(void)n;return 0;}
int mprotect(void *p,size_t n,int f){
 (void)n;(void)f;
 if(p==(void *)arena)return 0;            /* the trampoline page */
 if(!seen_at_patch)seen_at_patch=original; /* first touch of the player's code */
 return fail_code?-1:0;
}
void clear_instruction_cache(unsigned long a,unsigned long b){assert(b>a);}
''' + writer + r'''
int main(void){
 for(unsigned pc=0;pc<2;pc++) {
  uint32_t code[4]={0xe59f3000,0xe92d4010,0x12345678,0};uint8_t guard[8];memcpy(guard,code,8);
  struct installed_hook hook={0};original=seen_at_patch=0;fail_code=0;
  void *returned=pc?install_pc_ldr_hook(&hook,(unsigned long)code,guard,(void *)1234,&original):
                    install_hook(&hook,(unsigned long)code,guard,(void *)1234,&original);
  assert(returned && original==returned && seen_at_patch==returned);
  assert(uninstall_hook(&hook));
  struct installed_hook failed={0};original=seen_at_patch=0;fail_code=1;
  returned=pc?install_pc_ldr_hook(&failed,(unsigned long)code,guard,(void *)1234,&original):
              install_hook(&failed,(unsigned long)code,guard,(void *)1234,&original);
  assert(!returned && !original && !memcmp(code,guard,8));
 }
 return 0;
}
''', ['core/services/rx3_hooks.c'], ['-Dmmap=audit_map', '-Dmunmap=audit_unmap', '-Dmprotect=audit_protect'])

    def test_prologue_check_sees_stock_bytes_under_our_own_detour(self):
        # The light theme detours the native rectangle painter; the browse
        # columns check that same prologue before they start. Seeing the detour
        # instead of the stock bytes refused the columns and the whole runtime.
        patch = (MODULES / 'core/firmware/rx3_patch.c').read_text()
        writer = 'int write_code(' + patch.split('int write_code(', 1)[1]
        self.run_units(r'''
#include "core/services/rx3_hooks.h"
#include "core/firmware/rx3_patch.h"
static uint32_t arena[1024];
void *mmap(void *a,size_t n,int p,int f,int d,off_t o) {
 (void)a;(void)n;(void)p;(void)f;(void)d;(void)o;return arena;
}
int munmap(void *p,size_t n){(void)p;(void)n;return 0;}
int mprotect(void *p,size_t n,int f){(void)p;(void)n;(void)f;return 0;}
void clear_instruction_cache(unsigned long a,unsigned long b){assert(b>a);}
''' + writer + r'''
int main(void){
 uint32_t code[4]={0xe1d131b0,0xe92d4ff0,0,0};uint8_t stock[8];memcpy(stock,code,8);
 void *original=0;struct installed_hook hook={0};
 assert(hook_original_code((unsigned long)code)==(const uint8_t *)code);
 assert(install_hook(&hook,(unsigned long)code,stock,(void *)1234,&original));
 assert(memcmp(code,stock,8));                                  /* detour live */
 assert(!memcmp(hook_original_code((unsigned long)code),stock,8)); /* check passes */
 assert(uninstall_hook(&hook));
 assert(hook_original_code((unsigned long)code)==(const uint8_t *)code);
 return 0;
}
''', ['core/services/rx3_hooks.c'], ['-Dmmap=audit_map', '-Dmunmap=audit_unmap', '-Dmprotect=audit_protect'])

    def test_patch_failure_restores_bytes_before_trampoline_release(self):
        patch = (MODULES / 'core/firmware/rx3_patch.c').read_text()
        writer = 'int write_code(' + patch.split('int write_code(', 1)[1]
        self.run_units(r'''
#include "core/services/rx3_hooks.h"
#include "core/firmware/rx3_patch.h"
static uint32_t arena[1024];
static unsigned protects,freed,fail_at,fail_twice;
void *mmap(void *a,size_t n,int p,int f,int d,off_t o) {
 (void)a;(void)n;(void)p;(void)f;(void)d;(void)o;return arena;
}
int munmap(void *p,size_t n){(void)p;(void)n;freed++;return 0;}
int mprotect(void *p,size_t n,int f){
 (void)p;(void)n;
 assert(f & PROT_EXEC); /* never make a native code page non-executable */
 protects++;return protects==fail_at || (fail_twice && protects==fail_at+1)?-1:0;
}
void clear_instruction_cache(unsigned long a,unsigned long b){assert(b>a);}
''' + writer + r'''
int main(void){
 for(unsigned pc=0;pc<2;pc++) for(unsigned failure=1;failure<=3;failure++) {
  uint32_t code[4]={0xe59f3000,0xe92d4010,0x12345678,0};
  uint8_t guard[8];memcpy(guard,code,8);struct installed_hook hook={0};
  protects=freed=0;fail_at=failure;fail_twice=failure==3;
  void *original=pc?install_pc_ldr_hook(&hook,(unsigned long)code,guard,(void *)1234,0):
                    install_hook(&hook,(unsigned long)code,guard,(void *)1234,0);
  assert(!original && !hook_is_installed(&hook));
  assert(!memcmp(code,guard,8) && freed==1);
 }
 uint32_t code[4]={1,2,3,4};uint8_t guard[8];memcpy(guard,code,8);
 struct installed_hook hook={0};protects=freed=fail_at=fail_twice=0;
 assert(install_hook(&hook,(unsigned long)code,guard,(void *)1234,0));
 fail_at=protects+2; /* RX restoration on detach */
 assert(!detach_hook(&hook) && hook_is_installed(&hook) && !freed);
 assert(code[0]==0xe51ff004 && code[1]==1234);
 fail_at=0;assert(uninstall_hook(&hook) && freed==1 && !memcmp(code,guard,8));
 assert(write_code((unsigned long)code,guard,0)==-1);
 assert(write_code((unsigned long)code,guard,9)==-1);
 return 0;
}
''', ['core/services/rx3_hooks.c'], ['-Dmmap=audit_map', '-Dmunmap=audit_unmap', '-Dmprotect=audit_protect'])

    def test_core_rejection_keeps_originals_when_restore_fails(self):
        core = MODULES / 'core/rx3_core_hook.c'
        # Shared input, audio and fill hooks belong to their services now; the
        # core's own performance hooks remain its to remove.
        hooks = {'beatfx_xpad_ctor':'beatfx_xpad_ctor', 'beat_jump':'on_key_beat_jump',
                 'slip_loop':'on_key_slip_loop', 'beat_loop':'on_key_beat_loop',
                 'hot_cue':'on_key_hot_cue', 'set_beatfx':'set_beatfx_selected',
                 'touch':'solve_touch', 'draw_image':'draw_image', 'image_info':'image_info',
                 'draw_text':'draw_text', 'load':'load', 'audio_start':'audio_start'}
        declarations = '\n'.join(f'static int {hook}_hook; static void *original_{original};'
                                  for hook, original in hooks.items())
        setup = '\n'.join(f'original_{original}=(void *)1;' for original in hooks.values())
        verify = '\n'.join(f'assert(original_{original}==(&{hook}_hook==failed?(void *)1:0));'
                                   for hook, original in hooks.items())
        rejection = core.read_text().split('reject_performance_hooks:\n', 1)[1].split('\n}', 1)[0]
        self.run_units(declarations + r'''
static int *failed;
static int uninstall_hook(int *hook){return hook!=failed;}
static void park_native_performance_touches(int x){(void)x;}
static void rx3_modules_stop(void){}
static void rx3_utility_remove(void){}
static void log_line(const char *text){(void)text;}
''' + function(core, 'uninstall_performance_hooks') + '\nstatic void reject(void){\n' + rejection + '\n}\n' +
        'int main(void){\n' + setup + '\nfailed=&load_hook;reject();\n' + verify + '\n' + setup +
        '\nfailed=&audio_start_hook;reject();\n' + verify + '\nreturn 0;}\n', [])

    def test_glyph_atlas_whose_sizes_overflow_32_bits_is_refused(self):
        # 0x8000 x 0x8000 x 2 bytes x 2 states is 2^32: zero in 32-bit arithmetic.
        self.run_units(r'''
static void log_line(const char *t){(void)t;}
static void log_number(const char *t,unsigned long n){(void)t;(void)n;}
static int rx3_read_exactly(int fd,void *b,size_t n){(void)fd;(void)b;(void)n;return -1;}
static int rx3_image_is_light(void){return 0;}
#include "core/ui/rx3_pad_atlas.h"
int main(void){
 static uint8_t blob[64];
 struct rx3_pad_atlas_header head={{'R','X','3','G','L','Y','F','1'},0x8000,1,2,0,0,0};
 struct rx3_pad_glyph glyph={'A',0x8000,8,0,40};
 memcpy(blob,&head,sizeof head);memcpy(blob+sizeof head+2*4,&glyph,sizeof glyph);
 assert(!pad_atlas_is_sound(blob,sizeof blob));
 head.cell_height=2;glyph.width=2;memcpy(blob,&head,sizeof head);
 memcpy(blob+sizeof head+2*4,&glyph,sizeof glyph);
 assert(pad_atlas_is_sound(blob,sizeof blob));
 return 0;
}
''', [], ['-Wno-unused-function'])

    def test_sample_retrigger_survives_audio_cursor_publication(self):
        self.run_units(r'''
typedef struct rx3_stereo Float2;
#include "samples/rx3_samples_decl.h"
static struct sample_slot voices[8];
static unsigned inject;
static int interleaved_cas(volatile unsigned *p,unsigned old,unsigned next){
 if(inject){inject=0;samples_voice_command(&voices[0],0);}
 return __atomic_compare_exchange_n(p,&old,next,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);
}
#define __sync_bool_compare_and_swap interleaved_cas
#include "samples/rx3_samples_audio.h"
int main(void){
 int16_t pcm[32];for(unsigned i=0;i<32;i++)pcm[i]=16384;
 Float2 output[16]={0};
 for(unsigned i=0;i<8;i++)voices[i].position=SAMPLE_SLOT_IDLE;
 voices[0]=(struct sample_slot){pcm,16,0,SAMPLE_MODE_ONCE,100};
 inject=1;samples_mix(voices,output,16,100);
 assert(samples_voice_position(&voices[0])==0 && output[0].left==0.25f);
 memset(output,0,sizeof(output));samples_mix(voices,output,16,100);
 assert(samples_voice_position(&voices[0])==SAMPLE_SLOT_IDLE && output[0].left==0.25f);
 /* Same cursor on a looping voice must also retain the new generation. */
 voices[0].mode=SAMPLE_MODE_LOOP;samples_voice_command(&voices[0],0);
 inject=1;samples_mix(voices,output,1,100);
 assert(samples_voice_position(&voices[0])==0);
 samples_mix(voices,output,1,100);assert(samples_voice_position(&voices[0])==1);
 samples_voice_command(&voices[0],SAMPLE_SLOT_IDLE);
 assert(samples_voice_position(&voices[0])==SAMPLE_SLOT_IDLE);
 /* Counter wrap cannot alter cursor decoding. */
 voices[0].position=~SAMPLE_CURSOR_MASK;samples_voice_command(&voices[0],0);
 assert(samples_voice_position(&voices[0])==0);
 return 0;
}
''', [], ['-Wno-unused-function'])

    def test_recolour_refreshes_table_offset_and_dimensions(self):
        self.run_units(r'''
#include "core/services/rx3_images.c"
static struct {uint8_t record[44];uint16_t pixels[4];} tables[2];
static unsigned current;
static void *lookup(unsigned id){(void)id;return tables[current].record;}
int main(void){
 for(unsigned i=0;i<2;i++){
  uint16_t w=2,h=1;uint32_t off=44;
  memcpy(tables[i].record+4,&w,2);memcpy(tables[i].record+6,&h,2);
  memcpy(tables[i].record+32,&off,4);tables[i].record[24]=1;
  tables[i].pixels[0]=0x07e0;tables[i].pixels[1]=i?0xffff:0x0000;
  tables[i].pixels[2]=0xf81f;tables[i].pixels[3]=0xffff;
 }
 static int owner;unsigned id=rx3_images.register_recolour(&owner,227,0x07e0,0xf800);
 assert(rx3_image_resolve(id,lookup,&tables[0]));assert(variants[0].pixels[0]==0xf800);
 current=1;assert(rx3_image_resolve(id,lookup,&tables[1]));assert(variants[0].pixels[1]==0xffff);
 uint32_t off=48;memcpy(tables[1].record+32,&off,4);
 assert(rx3_image_resolve(id,lookup,&tables[1]));assert(variants[0].pixels[0]==0xf81f);
 off=44;memcpy(tables[1].record+32,&off,4);uint16_t w=1,h=2;
 memcpy(tables[1].record+4,&w,2);memcpy(tables[1].record+6,&h,2);
 assert(rx3_image_resolve(id,lookup,&tables[1]));assert(variants[0].source_width==1 && variants[0].source_height==2);
 current=0;assert(rx3_image_resolve(id,lookup,&tables[0]));assert(variants[0].pixels[1]==0);
 return 0;
}
''', [])

    def test_decoder_helper_propagates_missing_and_empty_replies(self):
        source = (MODULES / 'decoder-sleep/apply.sh').read_text()
        helper = source.split("<<'DEBUG_HELPER'\n", 1)[1].split('\nDEBUG_HELPER', 1)[0]
        # Same helper and delimiter, on a private loopback port; shorten timeout.
        for reply in (None, b'\0', b'console reply\0'):
            with self.subTest(reply=reply), socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as server:
                server.bind(('127.0.0.1', 0));server.settimeout(2)
                port = server.getsockname()[1]
                errors = []
                def receive():
                    try:
                        data, peer = server.recvfrom(1024)
                        if data != b'bufsleep 0 100000\n': errors.append(data)
                        if reply is not None: server.sendto(reply, peer)
                    except Exception as error: errors.append(error)
                worker = threading.Thread(target=receive);worker.start()
                with tempfile.TemporaryDirectory() as directory:
                    path = pathlib.Path(directory) / 'helper.sh'
                    path.write_text(helper.replace('/20000', f'/{port}').replace('sleep 1', 'sleep 0.05'))
                    result = subprocess.run(['/bin/bash', str(path), 'bufsleep', '0', '100000'],
                                            capture_output=True, text=True, timeout=3)
                worker.join(timeout=3)
                self.assertFalse(worker.is_alive());self.assertFalse(errors)
                self.assertEqual(result.returncode == 0, reply == b'console reply\0')
                if reply == b'console reply\0': self.assertEqual(result.stdout, 'console reply\n')
        self.assertNotIn('applied to both decks', source)

    def test_shifter_seed_matches_previous_reset_history(self):
        self.run_units(r'''
#include "keyshift/rx3_pitch_shift.h"
int main(void){
 float history[RX3_SHIFT_HISTORY*2],expected[RX3_SHIFT_HISTORY*2],input[8194];
 for(unsigned i=0;i<8194;i++)input[i]=(float)((int)i-4000)*0.001f;
 unsigned sizes[]={1,3,128,511,4096,4097};
 for(unsigned n=0;n<sizeof(sizes)/sizeof(sizes[0]);n++) {
  unsigned frames=sizes[n];struct rx3_shifter a={0},b={0};
  rx3_shifter_init(&a,expected);
  for(unsigned i=0;i<RX3_SHIFT_HISTORY;i++) {
   expected[i*2]=input[(i%frames)*2];expected[i*2+1]=input[(i%frames)*2+1];
  }
  a.written=RX3_SHIFT_HISTORY;rx3_shifter_seed(&b,history,input,frames);
  assert(!memcmp(history,expected,sizeof(history)));
  b.history=a.history;assert(!memcmp(&a,&b,sizeof(a)));
 }
 return 0;
}
''', [], ['-Wno-unused-function'])

    def test_legacy_stems_fallback_reads_valid_prefix_once(self):
        load = function(MODULES / 'stems/rx3_stems_loader.h', 'stems_load_set')
        self.run_units(r'''
#include "stems/rx3_stems_io.h"
struct stem_payload {unsigned frames,block_size;};
static unsigned calls[3],released,fail_index,mismatch;
static int stems_load_payload(int fd,struct stem_payload *p,unsigned resident,const struct stems_io *io){
 (void)io;
 assert(fd>=0 && fd<3);calls[fd]++;assert(resident==10u+(unsigned)fd*100u);
 if((unsigned)fd==fail_index && !mismatch)return 0;
 p->block_size=100;p->frames=(unsigned)fd==fail_index && mismatch?42:100;
 return 1;
}
static void release_payload(struct stem_payload *p){released+=p->block_size!=0;memset(p,0,sizeof(*p));}
''' + load + r'''
int main(void){
 int fds[3]={0,1,2};
 for(unsigned failure=0;failure<4;failure++)for(unsigned different=0;different<2;different++) {
  if(different && failure==0)continue;
  struct stem_payload next[3]={0};memset(calls,0,sizeof(calls));released=0;
  fail_index=failure;mismatch=different;
  unsigned count=stems_load_set(fds,next,10,0);
  assert(count==(failure<3?failure:3));
  for(unsigned i=0;i<3;i++)assert(calls[i]==(i<=failure));
  assert(released==(different && failure<3));
  for(unsigned i=0;i<count;i++)assert(next[i].frames==100 && next[i].block_size==100);
 }
 return 0;
}
''', [], ['-Wno-unused-function'])

    def test_search_stop_waits_for_native_callback_before_release(self):
        self.run_units(r'''
#include "search-latin/rx3_search_module.c"
static unsigned entered,allow_exit,detached,released;
static void original(uint16_t *text,void *context,int length){
 (void)text;(void)context;(void)length;
 __atomic_store_n(&entered,1,__ATOMIC_SEQ_CST);
 while(!__atomic_load_n(&allow_exit,__ATOMIC_SEQ_CST))usleep(1000);
}
static int detach(struct installed_hook *h){(void)h;__atomic_store_n(&detached,1,__ATOMIC_SEQ_CST);return 1;}
static int release(struct installed_hook *h){(void)h;assert(!search_callbacks);released++;return 1;}
static const struct rx3_services services={.detach_hook=detach,.release_hook=release};
static void *callback(void *arg){(void)arg;hooked_search_shape(0,0,0);return 0;}
static void *stop(void *arg){(void)arg;search_latin_feature_remove();return 0;}
int main(void){
 framework=&services;original_search_shape=original;pthread_t a,b;
 assert(!pthread_create(&a,0,callback,0));
 while(!__atomic_load_n(&entered,__ATOMIC_SEQ_CST))usleep(1000);
 assert(!pthread_create(&b,0,stop,0));
 while(!__atomic_load_n(&detached,__ATOMIC_SEQ_CST))usleep(1000);
 assert(original_search_shape==original);
 __atomic_store_n(&allow_exit,1,__ATOMIC_SEQ_CST);
 pthread_join(a,0);pthread_join(b,0);
 assert(released==1 && !original_search_shape && !search_callbacks);return 0;
}
''', [], ['-pthread'])

    def test_samples_settings_reach_the_pads(self):
        """A bank's loop mode, pad trims and SHIFT silence used to stay at zero:
        only colours and volume were published, so every pad played at gain 0."""
        publish = function(MODULES / 'samples/rx3_samples_feature.h', 'samples_publish_config')
        self.run_units(r'''
#include <assert.h>
#define SAMPLES_PAD_COUNT 8u
struct samples_config { unsigned int volume, colour[SAMPLES_PAD_COUNT], mode[SAMPLES_PAD_COUNT],
                        gain[SAMPLES_PAD_COUNT], shift_silence; };
static struct samples_config samples_config;
static unsigned int samples_volume, samples_volume_touched;
''' + publish + r'''
int main(void){
 struct samples_config wanted = {0};
 for (unsigned int pad = 0; pad < SAMPLES_PAD_COUNT; pad++) {
  wanted.colour[pad] = pad + 1u; wanted.mode[pad] = pad & 3u; wanted.gain[pad] = 100u - pad; }
 wanted.volume = 75u; wanted.shift_silence = 1u;
 samples_publish_config(&wanted);
 for (unsigned int pad = 0; pad < SAMPLES_PAD_COUNT; pad++)
  assert(samples_config.gain[pad] == 100u - pad && samples_config.mode[pad] == (pad & 3u));
 assert(samples_config.shift_silence == 1u && samples_volume == 75u);
 return 0;
}
''', [])

    def test_now_playing_sends_a_change_only_when_a_deck_changed(self):
        source = MODULES / 'now-playing/rx3_now_playing_feature.h'
        parts = ''.join(function(source, name) + '\n' for name in (
            'now_playing_put', 'now_playing_literal', 'now_playing_unsigned',
            'now_playing_signed', 'now_playing_title', 'now_playing_read_deck'))
        text = source.read_text()
        # Its string literals hold braces, so cut at the closing brace in column 0.
        start = text.index('static int now_playing_send(')
        send = text[start:text.index('\n}\n', start) + 3]
        self.run_units(r'''
#include <assert.h>
#define NOW_PLAYING_TITLE_UNITS 128u
#define NOW_PLAYING_DATAGRAM_MAX 2048u
#define NOW_PLAYING_AF_INET 2
#define NOW_PLAYING_PORT 50123u
#define NOW_PLAYING_BROADCAST 0u
#define NOW_PLAYING_DONTWAIT 0
typedef int (*now_playing_deck_int_fn)(unsigned int);
typedef int (*now_playing_on_air_fn)(unsigned int, int);
static int bpm_value = 12800;
static int stub_int(unsigned int deck) { (void)deck; return bpm_value; }
static int stub_air(unsigned int deck, int x) { (void)x; return deck == 0; }
#define NOW_PLAYING_PLAY_BPM   ((unsigned long)stub_int)
#define NOW_PLAYING_PLAY_TEMPO ((unsigned long)stub_int)
#define NOW_PLAYING_PLAY_MODE  ((unsigned long)stub_int)
#define NOW_PLAYING_ON_AIR     ((unsigned long)stub_air)
struct now_playing_address { uint16_t family, port; uint32_t address; uint8_t zero[8]; };
struct now_playing_deck { volatile unsigned int revision; uint8_t loaded; uint32_t track_id;
                          uint16_t title[NOW_PLAYING_TITLE_UNITS]; };
struct now_playing_text { char bytes[NOW_PLAYING_DATAGRAM_MAX]; unsigned int length; };
static struct now_playing_deck now_playing_decks[2];
static unsigned int now_playing_sequence;
static struct now_playing_text now_playing_last_decks;
static int now_playing_screen_title;
static void now_playing_read_title(unsigned int index, uint16_t *title) { (void)index; (void)title; }
static int now_playing_socket;
static const uint16_t now_playing_no_title[1] = {0};
static unsigned int sent;
static char last[NOW_PLAYING_DATAGRAM_MAX];
static long sendto(int fd, const void *data, size_t n, int flags, const void *to, unsigned int size)
{ (void)fd; (void)flags; (void)to; (void)size; memcpy(last, data, n); last[n] = 0; sent++; return (long)n; }
''' + parts + send + r'''
int main(void){
 now_playing_decks[0].loaded = 1; now_playing_decks[0].track_id = 2;
 now_playing_decks[0].title[0] = 'D'; now_playing_decks[0].title[1] = 'O';
 now_playing_send("start", 0); assert(sent == 1 && strstr(last, "\"sequence\":0"));
 /* The player's status updates repeat; nothing a listener sees moved. */
 for (int i = 0; i < 50; i++) now_playing_send("change", 1);
 assert(sent == 1);
 bpm_value = 12900; now_playing_send("change", 1);
 assert(sent == 2 && strstr(last, "\"sequence\":1") && strstr(last, "\"bpmX100\":12900"));
 now_playing_send("heartbeat", 0); assert(sent == 3 && strstr(last, "\"title\":\"DO\""));
 return 0;
}
''', [])

    def test_now_playing_retains_live_hooks_and_drains_before_release(self):
        remove = function(MODULES / 'now-playing/rx3_now_playing_feature.h', 'now_playing_feature_remove')
        self.run_units(r'''
#include "core/api/rx3_module_api.h"
static unsigned now_playing_callbacks,detached,released,fail;
static int now_playing_running,now_playing_thread_started;
static pthread_t now_playing_thread;
static int now_playing_wake[2]={-1,-1},now_playing_socket=-1;
static struct installed_hook now_playing_mixer_hook,now_playing_unload_hook,now_playing_load_hook,now_playing_status_hook;
static void *original_now_playing_mixer,*original_now_playing_unload,*original_now_playing_load,*original_now_playing_status;
#define NOW_PLAYING_DONTWAIT 0
static int send(int fd,const void *data,size_t n,int flags){(void)fd;(void)data;(void)n;(void)flags;return 1;}
static int detach(struct installed_hook *h){(void)h;__atomic_add_fetch(&detached,1,__ATOMIC_SEQ_CST);return !fail;}
static int release(struct installed_hook *h){(void)h;assert(!now_playing_callbacks);released++;return 1;}
static const struct rx3_services services={.detach_hook=detach,.release_hook=release};
static const struct rx3_services *framework=&services;
''' + remove + r'''
static void *stop(void *arg){(void)arg;now_playing_feature_remove();return 0;}
int main(void){
 original_now_playing_mixer=original_now_playing_unload=original_now_playing_load=original_now_playing_status=(void *)1;
 fail=1;now_playing_feature_remove();assert(!released && original_now_playing_load);
 fail=0;detached=0;now_playing_callbacks=1;pthread_t thread;
 assert(!pthread_create(&thread,0,stop,0));
 while(__atomic_load_n(&detached,__ATOMIC_SEQ_CST)<4)usleep(1000);
 assert(original_now_playing_load);
 __atomic_store_n(&now_playing_callbacks,0,__ATOMIC_SEQ_CST);pthread_join(thread,0);
 assert(released==4 && !original_now_playing_load && !original_now_playing_mixer);
 return 0;
}
''', [], ['-pthread'])

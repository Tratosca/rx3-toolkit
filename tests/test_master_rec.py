# SPDX-License-Identifier: MPL-2.0
"""The copy MASTER REC writes to USB1 beside rbp's own recording."""

import unittest

from tests import test_framework

PRELUDE = r'''
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "master-rec/rx3_rec_copy.h"
static uint64_t room=1ull<<40;
static uint64_t rec_free_bytes(const char *directory){(void)directory;return room;}
static unsigned logged;
static void rec_log(const char *line,int number){(void)line;(void)number;logged++;}
static struct rec_copy c={.fd=-1};
static uint8_t block[32768],file[1<<22];
static uint32_t tone;                     /* every 32-bit frame is its own number */
static void push(unsigned blocks){
    while(blocks--){
        for(unsigned i=0;i<sizeof(block);i+=4,tone++)memcpy(block+i,&tone,4);
        rec_push(&c,block,sizeof(block));
    }
}
static int drain(void){int last=0,got;while(rec_step(&c,&got))if(got)last=got;return last;}
static long load(const char *name){
    char path[128];snprintf(path,sizeof(path),"%s/%s",c.directory,name);
    FILE *f=fopen(path,"rb");if(!f)return -1;
    long n=(long)fread(file,1,sizeof(file),f);fclose(f);return n;
}
static uint32_t word(unsigned at){uint32_t v;memcpy(&v,file+at,4);return v;}
/* A finished file: sizes, number and every frame from `first` on. */
static void check(const char *name,uint32_t first,uint32_t blocks){
    uint32_t bytes=blocks*(uint32_t)sizeof(block);
    assert(load(name)==(long)(REC_HEADER+bytes));
    assert(word(4)==bytes+108 && word(112)==bytes && !memcmp(file+59,name+3,3));
    assert(!memcmp(file,"RIFF",4));
    for(uint32_t i=0;i<bytes/4;i++)assert(word(REC_HEADER+i*4)==first+i);
}
static void setup(void){
    char name[]="/tmp/rx3recXXXXXX";assert(mkdtemp(name));
    strcpy(c.directory,name);c.ring=malloc(REC_RING);memcpy(c.header,"RIFF",4);
}
'''


class MasterRecTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def run_copy(self, body):
        self.run_units(PRELUDE + 'int main(void){setup();\n' + body + '\nreturn 0;}', [],
                       flags=('-Wno-unused-function',))

    def test_track_mark_splits_the_copy_at_the_same_frame(self):
        self.run_copy(r'''
assert(rec_begin(&c,1));
for(unsigned i=0;i<40;i++){push(3);drain();}       /* past the end of the ring */
push(1);assert(rec_begin(&c,2));push(5);rec_end(&c);push(4);
assert(drain()==2 && !rec_active(&c));
check("REC001.WAV",0,121);check("REC002.WAV",121*8192,5);
assert(load("RECTMP.WAV")<0 && !c.dropped);''')

    def test_a_recording_on_the_drive_is_never_replaced(self):
        self.run_copy(r'''
assert(rec_begin(&c,7));push(2);rec_end(&c);assert(drain()==7);
assert(rec_begin(&c,7));push(1);rec_end(&c);assert(drain()==8);
check("REC007.WAV",0,2);check("REC008.WAV",2*8192,1);
assert(rec_begin(&c,999));rec_end(&c);assert(drain()==999);
assert(rec_begin(&c,999));push(1);rec_end(&c);assert(drain()==0 && c.fd<0);''')

    def test_a_slow_drive_never_holds_the_recorder(self):
        self.run_copy(r'''
assert(rec_begin(&c,1));push(70);                  /* 64 blocks fill the ring */
assert(c.dropped==6*sizeof(block));
/* Marks run out before the one that ends the file does. */
unsigned accepted=0;for(int i=2;i<30;i++)accepted+=(unsigned)rec_begin(&c,i);
assert(accepted==REC_MARKS-2);
rec_end(&c);drain();assert(!rec_active(&c));check("REC001.WAV",0,64);''')

    def test_a_leaving_drive_keeps_what_was_handed_over(self):
        self.run_copy(r'''
assert(rec_begin(&c,1));push(3);drain();push(1);
rec_revoke(&c);push(2);assert(!rec_begin(&c,2));
assert(drain()==1 && c.revoked==REC_RELEASED && !c.busy);
check("REC001.WAV",0,4);
push(1);assert(!rec_begin(&c,2));rec_end(&c);drain();
assert(load("REC002.WAV")<0 && load("RECTMP.WAV")<0);
assert(rec_begin(&c,2));push(1);rec_end(&c);assert(drain()==2);  /* the next one */
rec_begin(&c,3);rec_end(&c);rec_revoke(&c);assert(!rec_begin(&c,4));drain();''')

    def test_a_full_drive_ends_the_copy_with_a_whole_file(self):
        self.run_copy(r'''
room=REC_MARGIN+3*65536;
assert(rec_begin(&c,1));push(20);int got,closed=0;
while(rec_step(&c,&got))if(got)closed=got;
assert(closed==1 && logged);check("REC001.WAV",0,6);
rec_end(&c);assert(drain()==0);
room=REC_MARGIN-1;assert(rec_begin(&c,2));push(4);rec_end(&c);
assert(drain()==0 && load("RECTMP.WAV")<0 && !rec_active(&c));''')

    def test_a_missing_folder_or_a_dead_file_is_survived(self):
        self.run_copy(r'''
char real[64];strcpy(real,c.directory);strcpy(c.directory,"/nowhere/PIONEER REC");
assert(rec_begin(&c,1));push(9);rec_end(&c);assert(drain()==0 && !rec_active(&c));
strcpy(c.directory,real);
assert(rec_begin(&c,1));drain();close(c.fd);push(4);assert(drain()==0);
assert(c.fd<0);rec_end(&c);assert(drain()==0 && !rec_active(&c));''')

    def test_two_threads_share_the_ring(self):
        self.run_copy(r'''
extern void *consume(void *);
pthread_t thread;assert(!pthread_create(&thread,0,consume,0));
for(int number=1;number<=6;number++){
    assert(rec_begin(&c,number));
    for(unsigned i=0;i<30;i++){while(REC_RING-(c.written-REC_LOAD(c.read))<sizeof(block))usleep(50);push(1);}
}
rec_end(&c);while(rec_active(&c))usleep(100);
pthread_cancel(thread);pthread_join(thread,0);
static const char *names[]={"REC001.WAV","REC002.WAV","REC003.WAV","REC004.WAV","REC005.WAV","REC006.WAV"};
for(unsigned i=0;i<6;i++)check(names[i],i*30*8192,30);
return 0;}
void *consume(void *u){for(;;){int got;if(!rec_step(&c,&got))usleep(50);}return u;
''')


if __name__ == "__main__":
    unittest.main()

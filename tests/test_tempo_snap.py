# SPDX-License-Identifier: MPL-2.0
"""The fader position Tempo Snap hands to rbp plays a whole BPM."""

import unittest

from tests import test_framework


class TempoSnapTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def test_the_tempo_rbp_computes_plays_a_whole_bpm(self):
        self.run_units(r'''
#include "tempo-snap/rx3_tempo_snap.h"
static const struct tempo_range ranges[4]={{6,2,0.5},{10,5,0.2},{16,5,0.2},{100,50,0.02}};
/* playengine::Tempo::setSliderPosition: float product, then trunc in double. */
static int rbp_units(const struct tempo_range *r,float position) {
    float product=position*(float)r->percent;
    return (int)((double)product*r->inverse_step*100.0)*r->step;
}
static double distance(double a,double b){return a>b?a-b:b-a;}
int main(void) {
    for(unsigned i=0;i<3;i++) for(unsigned bpm=6000;bpm<=19000;bpm+=7) {
        const struct tempo_range *r=&ranges[i];
        double own=bpm/100.0,low=own*(1-r->percent/100.0),high=own*(1+r->percent/100.0),last=0;
        for(int p=-250;p<=250;p++) {
            float position=(float)p/250.0f,snapped=tempo_snap_position(bpm,r,position);
            assert(snapped>=-1.0f && snapped<=1.0f);
            double asked=own*(1+(double)position*r->percent/100.0);
            double played=own*(1+rbp_units(r,snapped)/10000.0);
            double whole=(double)(int)(played+0.5);
            assert(distance(played,whole)<0.1);                       /* on a whole BPM */
            assert(played>=whole-1e-9 || distance(played,high)<0.1);  /* reads x.0, not x.9 */
            if(asked-0.5>low && asked+0.5<high) assert(distance(played,asked)<0.6); /* the nearest */
            assert(played>=last);                                     /* never runs backwards */
            last=played;
        }
    }
    /* A 128 BPM track at +-10 %. */
    assert(rbp_units(&ranges[1],tempo_snap_position(12800,&ranges[1],0.03f))==0);
    assert(rbp_units(&ranges[1],tempo_snap_position(12800,&ranges[1],0.08f))==80);
    /* No BPM, or a position rbp refuses: the fader keeps its own value. */
    assert(tempo_snap_position(0,&ranges[1],0.33f)==0.33f);
    assert(tempo_snap_position(0xffff,&ranges[1],0.33f)==0.33f);
    assert(tempo_snap_position(12800,&ranges[1],1.5f)==1.5f);
    return 0;
}
''', [], flags=('-Wno-unused-function',))


if __name__ == "__main__":
    unittest.main()

# SPDX-License-Identifier: MPL-2.0
import pathlib
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch
from app.services import key_match
from app.localization import LocalizedError
from app.ui.bridge import Bridge
from app.runtime import build
from tests import test_framework

class KeyMatchTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def test_rules_and_build_configuration(self):
        self.assertEqual(key_match.settings(), {'key-match.rules': '0'})
        for saved in range(16):
            self.assertEqual(key_match.settings(saved), {'key-match.rules': str(saved & 14)})
        for bad in (True, None, -1, 16, '3', '$(id)'):
            with self.assertRaises(LocalizedError): key_match.settings(bad)
        result=SimpleNamespace(output='autoexec.bin',size=1,sha256='x',patches=('key-match',))
        bridge=Bridge()
        with tempfile.TemporaryDirectory() as drive:
            with patch('app.ui.bridge.build_module.build_runtime',return_value=result) as writer, patch.object(bridge,'_settle'):
                bridge._build('1.19',['key-sync'],pathlib.Path('key'),pathlib.Path(drive),None,build.Cancellation(),1,'identical',15)
            self.assertEqual(writer.call_args.kwargs['supplied_files'],{})
            self.assertIn('key-match.rules = 14\n',(pathlib.Path(drive)/'RX3_RUNTIME'/'settings.cfg').read_text())

    def test_harmonic_modules_have_independent_selection_and_sync_dependencies(self):
        definitions = build.discover_patches(None, '1.19')
        expected = {'keyshift': ['core', 'keyshift'], 'key-match': ['core', 'key-match'],
                    'key-sync': ['core', 'keyshift', 'key-match', 'key-sync']}
        for selected, ids in expected.items():
            self.assertEqual([p.patch_id for p in build.resolve_patches(definitions, [selected])], ids)
        bridge = Bridge()
        enabled = bridge.mod_selection('1.19', [], 'key-sync', True)['value']
        self.assertEqual(set(enabled), set(expected['key-sync']))
        for dependency in ('keyshift', 'key-match'):
            disabled = bridge.mod_selection('1.19', enabled, dependency, False)['value']
            self.assertNotIn('key-sync', disabled)
        self.assertNotIn('key-match', build.required_closure(definitions, ['keyshift']))

    def test_directed_harmonic_rules_exhaustively(self):
        self.run_units(r'''
#include "core/api/rx3_harmony.h"
int main(void) {
    assert(rx3_match_rules(0)==2 && rx3_match_rules("")==2);
    assert(rx3_match_rules("15")==14 && rx3_match_rules("1")==0);
    assert(rx3_match_rules("16")==2 && rx3_match_rules("2x")==2);
    assert(rx3_match_rules("-1")==2 && rx3_match_rules("$(id)")==2);
    for(int a=0;a<24;a++)for(int b=0;b<24;b++)for(unsigned mask=0;mask<16;mask++) {
        int delta=(b/2-a/2+12)%12;
        int expected=0;
        if((a%2)==(b%2)) {
            if((mask&2)&&delta==2)expected=2;
            if((mask&4)&&delta==7)expected=4;
            if((mask&8)&&delta==4)expected=8;
        }
        if(rx3_camelot_compatible(a,b))expected=0;
        assert(rx3_camelot_extended(a,b,mask)==expected);
    }
    assert(!rx3_camelot_extended(14,13,15)); /* 8A -> 7B: no added diagonal */
    assert(!rx3_camelot_extended(13,14,15));
    assert(!rx3_camelot_extended(14,17,1)); /* opposite diagonal */
    assert(rx3_camelot_extended(14,18,2)); /* 8A -> 10A */
    assert(!rx3_camelot_extended(18,14,2)); /* energy is directed */
    assert(!rx3_camelot_extended(-1,0,15));assert(!rx3_camelot_extended(0,24,15));
    return 0;
}
''',[])

    def test_native_module_classifies_without_touching_green_or_unknown(self):
        self.run_units(r'''
#include "core/api/rx3_module_api.h"
#include "key-match/rx3_key_match_module.c"
static unsigned installs,fail_install,draw_category=120,draw_image=0xa12;
static unsigned registered,fail_registration;
static struct {unsigned source;uint16_t from,to;} variants_seen[24];
static int shown;
static int native_icon(unsigned c,int selected,int side){(void)selected;return side?228:(c==52?227:225);}
static int native_show(void *w,int object,int im){(void)w;(void)object;shown=im;return 1;}
static void native_set(unsigned side,unsigned row){(void)row;assert(icon(draw_category,0,side)==227);show_icon(0,0,draw_image);}
static void *install(struct installed_hook *h,unsigned long addr,const uint8_t g[8],void *r,void **o){
    (void)h;(void)g;(void)o;assert(r);installs++;
    if(installs==fail_install)return 0;
    if(addr==SET_ICON)return (void *)native_set;
    if(addr==SHOW_ICON)return (void *)native_show;
    assert(addr==ICON_ID);return (void *)native_icon;
}
static unsigned reg(unsigned source,uint16_t from,uint16_t to){
    assert(registered<24);
    if(++registered==fail_registration)return 0;
    assert(source>=0xa0f&&source<=0xa13&&from==2016);
    variants_seen[registered-1].source=source;
    variants_seen[registered-1].from=from;variants_seen[registered-1].to=to;
    return 0x1700+registered-1;
}
static int add_marker(const struct rx3_browse_marker *m){assert(m==&markers);return 1;}
static const struct rx3_browse_service browse={.add_marker=add_marker};
static const struct rx3_image_service images={.recolour=reg};
/* The core releases the images when the module stops. */
static void core_stop(void){stop();registered=0;}
static const char *chosen;
static const char *value(const char *key){assert(!strcmp(key,"key-match.rules"));return chosen;}
static const struct rx3_settings_service settings={value};
static const struct rx3_services api={.hook=install,.images=&images,.browse=&browse,.settings=&settings};
static void expect_colour(unsigned id,unsigned source,uint16_t rgb){
    assert(id>=0x1700 && id<0x1700+registered);
    assert(variants_seen[id-0x1700].source==source && variants_seen[id-0x1700].to==rgb);
}
int main(void){
    chosen="15";assert((rx3_framework=&api,start()));assert(rules==14 && registered==15);
    unsigned categories[]={KEY_YELLOW,KEY_ORANGE,KEY_RED};
    unsigned candidates[]={19,5,23}; /* from 8A: 10A, 3A, 12A */
    uint16_t rgb[]={0xffe0,0xfc00,0xf800};
    for(unsigned c=0;c<3;c++) {
        assert(category(15,0,candidates[c],7)==categories[c]);
        assert(category(15,0,candidates[c],15)==categories[c]);
        assert(category(15,0,candidates[c],52)==52); /* native green wins */
        draw_category=categories[c];
        for(unsigned selected=0;selected<2;selected++) {
            assert(icon(categories[c],selected,0)==227);
            assert(icon(categories[c],selected,1)==228); /* native side policy */
        }
        for(draw_image=0xa0f;draw_image<=0xa13;draw_image++) {
            set_icon(0,0);expect_colour(shown,draw_image,rgb[c]);
            assert(!composing && !pending_colour);
            show_icon(0,0,draw_image);assert(shown==(int)draw_image);
        }
    }
    draw_image=0xa12;draw_category=52;set_icon(0,0);assert(shown==0xa12);
    assert(category(15,0,15,15)==15);
    assert(category(0,0,19,7)==7 && category(15,0,0,7)==7);
    assert(category(25,0,19,7)==7 && category(15,0,25,7)==7);
    /* F# (2B) -> Abm (1A) and Bbm (3A): never add a diagonal marker. */
    assert(category(4,0,1,7)==7 && category(4,0,5,7)==7);
    assert(category(4,0,1,52)==52 && category(4,0,5,52)==52);
    /* The stock Traffic Light's matches turn green, and only against a known reference. */
    assert(category(4,1u<<0,1,7)==52 && category(4,1u<<23,24,7)==52 && category(4,1u<<0,5,7)==7);
    assert(category(0,1u<<0,1,7)==7 && category(4,1u<<0,0,7)==7);
    for(unsigned mask=0;mask<16;mask++) {
        rules=mask;
        for(unsigned c=0;c<3;c++)
            assert(category(15,0,candidates[c],7)==((mask&(2u<<c))?categories[c]:7));
    }
    core_stop();
    chosen="1";assert((rx3_framework=&api,start()));assert(rules==0);core_stop();
    chosen="bad";assert((rx3_framework=&api,start()));assert(rules==2);core_stop();
    chosen=0;assert((rx3_framework=&api,start()));assert(rules==2);core_stop();
    for(unsigned failure=1;failure<=3;failure++) {
        installs=0;fail_install=failure;assert(!(rx3_framework=&api,start()));core_stop();
    }
    fail_install=0;
    for(unsigned failure=1;failure<=15;failure++) {
        installs=0;fail_registration=failure;assert(!(rx3_framework=&api,start()));core_stop();
    }
    return 0;
}
''',[])

    def test_recoloured_image_preserves_mask_and_bounds(self):
        self.run_units(r'''
#include "core/services/rx3_images.c"
static struct {uint32_t record[11];uint16_t pixels[4];} fixture;
static void *lookup(unsigned id){assert(id==227);return fixture.record;}
int main(void){
    assert(IMAGE_LIMIT>=15); /* all three colours and their native states fit */
    assert(recolour(0x07e0,0x07e0,0xffe0)==0xffe0);
    assert(recolour(0x07e0,0x07e0,0xf800)==0xf800);
    assert(recolour(0x07e0,0x07e0,0xfc00)==0xfc00);
    assert(recolour(0x03e0,0x07e0,0xfc00)==0x7a00); /* antialiasing */
    assert(recolour(0xf81f,0x07e0,0xfc00)==0xf81f); /* key mask */
    const unsigned char owner=1,other=2;
    uint8_t *record=(void *)fixture.record;
    uint16_t w=2,h=2;uint32_t offset=44;
    memcpy(record+4,&w,2);memcpy(record+6,&h,2);memcpy(record+32,&offset,4);record[24]=2;
    fixture.pixels[0]=0xf81f;fixture.pixels[1]=7755;fixture.pixels[2]=0xffff;fixture.pixels[3]=0;
    assert(!rx3_images_owned.register_recolour(0,227,7755,0xfc00));
    unsigned id=rx3_images_owned.register_recolour(&owner,227,7755,0xfc00);assert(id && rx3_image_count()==1);
    assert(rx3_image_resolve(id,lookup,&fixture));
    uint32_t resolved;memcpy(&resolved,(uint8_t *)variants[0].record+12,4);
    assert(resolved==(uint32_t)(unsigned long)variants[0].pixels);
    assert(variants[0].pixels[0]==0xf81f && variants[0].pixels[1]==0xfc00);
    assert(variants[0].pixels[2]==0xffff && variants[0].pixels[3]==0);
    rx3_images_owned.unregister_owner(&other);assert(rx3_image_count()==1);
    w=1025;memcpy(record+4,&w,2);assert(!rx3_image_resolve(id,lookup,&fixture));
    rx3_images_owned.unregister_owner(&owner);assert(!rx3_image_count());assert(!rx3_image_resolve(id,lookup,&fixture));
    for(unsigned i=0;i<IMAGE_LIMIT;i++)assert(rx3_images_owned.register_recolour(&owner,227,7755,0xfc00));
    assert(!rx3_images_owned.register_recolour(&owner,227,7755,0xfc00));
    return 0;
}
''',[])

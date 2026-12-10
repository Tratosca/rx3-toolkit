# SPDX-License-Identifier: MPL-2.0
"""Executable ownership rules: modules reach the core through its public API only."""
import pathlib
import re
import unittest

from app.runtime.build import discover_patches
from tests import test_framework

MODULES = test_framework.MODULES
from tests.test_runtime_transitions import function



class ModuleBoundaryTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    # Where the core still names a module, by file. The core should only serve
    # modules through core/api: each migration step removes its entries, and
    # the goal is an empty table. A name that disappears must leave the table
    # too, so it only ever shrinks.
    CORE_NAMES_MODULE = {
        # Step 7: the static descriptor list gives way to a linker section.
        ('runtime/rx3_composition.c', 'beatfx-eq'), ('runtime/rx3_composition.c', 'browse-columns'),
        ('runtime/rx3_composition.c', 'keyshift'), ('runtime/rx3_composition.c', 'key-match'),
        ('runtime/rx3_composition.c', 'logo'), ('runtime/rx3_composition.c', 'now-playing'),
        ('runtime/rx3_composition.c', 'samples'), ('runtime/rx3_composition.c', 'stems'),
        ('runtime/rx3_composition.c', 'touch-cue'), ('runtime/rx3_composition.c', 'dual-waveform'),
        # The core's log still has the name of the stems prototype it grew from.
        ('module.sh', 'stems'), ('rx3_core_hook.c', 'stems'), ('services/rx3_log.c', 'stems'),
        # The word, in a log line, not the logging module.
        ('services/rx3_log.c', 'logging'),
    }

    def test_core_names_no_module_outside_the_shrinking_exceptions(self):
        def code(source):
            text = source.read_text()
            if source.suffix == '.sh':
                return re.sub(r'(?m)(^|\s)#.*$', r'\1', text)
            return re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', ' ', text, flags=re.S))
        core = MODULES/'core'
        sources = {source: code(source) for source in core.rglob('*') if source.suffix in ('.c', '.h', '.sh')}
        found = set()
        for patch in discover_patches():
            if patch.patch_id == 'core':
                continue
            names = {patch.patch_id, patch.patch_id.replace('-', '_'), patch.namespace}
            pattern = re.compile(r'(?<![A-Za-z0-9])(?:' + '|'.join(map(re.escape, names)) + r')(?![A-Za-z0-9])', re.I)
            found |= {(str(source.relative_to(core)), patch.patch_id)
                      for source, text in sources.items() if pattern.search(text)}
        self.assertEqual(found - self.CORE_NAMES_MODULE, set(), 'the core names a module')
        self.assertEqual(self.CORE_NAMES_MODULE - found, set(), 'stale exception: drop it from the table')

    def test_all_module_includes_respect_public_api(self):
        for source in MODULES.rglob('*'):
            if source.suffix not in ('.h', '.c'):
                continue
            origin = source.relative_to(MODULES)
            for name in re.findall(r'^\s*#\s*include\s*"([^"]+)"', source.read_text(), re.M):
                target = (source.parent / name).resolve()
                with self.subTest(source=str(origin), include=name):
                    self.assertTrue(target.is_file(), 'unresolved local include')
                    self.assertTrue(target.is_relative_to(MODULES), 'include escapes module tree')
                    dest = target.relative_to(MODULES)
                    if origin.parts[:2] == ('core', 'api'):
                        self.assertEqual(dest.parts[:2], ('core', 'api'), 'public API exposes private implementation')
                    if origin.parts[0] == dest.parts[0]:
                        continue
                    # The core never includes a module; a module sees only the API.
                    self.assertNotEqual(origin.parts[0], 'core', 'core includes module code')
                    self.assertEqual(dest.parts[:2], ('core', 'api'), 'module depends on a sibling or core internals')

    def test_core_assets_are_shared_only_and_every_asset_has_one_package_owner(self):
        self.assertEqual({p.name for p in (MODULES/'core/assets').iterdir()}, {
            'glyph-atlas-dark.rgb565', 'glyph-atlas-light.rgb565',
            'status-none-selected.rgb565', 'status-none-selected-light.rgb565',
        })
        declared = set()
        patches = {patch.patch_id: patch for patch in discover_patches()}
        for patch in patches.values():
            for record in patch.files:
                source = (patch.directory / record.source).resolve()
                self.assertTrue(source.is_relative_to(patch.directory), 'module packages foreign content')
                self.assertNotIn(source, declared)
                declared.add(source)
        for asset in MODULES.glob('*/assets/*'):
            self.assertIn(asset, declared, f'unpackaged asset: {asset}')
        self.assertIn('rx3_asshole_artwork.h', patches['asshole-mode'].build_files)
        for source in (MODULES/'core').rglob('*'):
            if source.suffix in ('.c', '.h'):
                text = source.read_text()
                self.assertNotIn('title_eye_coverage', text)
                self.assertNotIn('rx3-samples-selected.rgb565', text)
                self.assertNotIn('rx3-key-selected.rgb565', text)
                self.assertNotIn('rx3-stems-selected.rgb565', text)

    def test_tab_artwork_has_one_owner_and_uses_that_owners_packaged_assets(self):
        # One published name per file: two modules staging the same name would share it.
        names = set()
        for patch in discover_patches():
            packaged = {item.target for item in patch.files}
            if 'module.sh' not in packaged:
                continue
            script = (patch.directory/'module.sh').read_text()
            for owner, name in re.findall(r'^\s*stage_panel_asset (\S+) (\S+) \|\|', script, re.M):
                self.assertEqual(owner, patch.patch_id)
                self.assertNotIn(name, names)
                names.add(name)
                sizes = set()
                for variant in ('', '-light'):
                    self.assertIn(name+variant+'.rgb565', packaged)
                    sizes.add((patch.directory/'assets'/(name+variant+'.rgb565')).stat().st_size)
                # A whole 180x50 strip, or a row's 90x50 half of the two-row strip.
                self.assertIn(sizes, ({180*50*2}, {90*50*2}))
        self.assertEqual(len(names), 12)

    def test_asshole_module_links_alone_and_releases_partial_artwork(self):
        self.run_units(r'''
#include "core/api/rx3_module_api.h"
extern const struct rx3_module rx3_asshole_module;
static const struct rx3_screen_client *claimed;
static unsigned registrations, removals, releases, fail_at, reject;
static unsigned bitmap(const void *who,unsigned source,const uint16_t *pixels,unsigned w,unsigned h) {
 assert(who && source==0xbf3 && pixels && w==26 && h==24);
 registrations++;return registrations==fail_at?0:0x1700+registrations;
}
static void remove_images(const void *who){assert(who);removals++;}
static int light(void){return 0;}
static int claim(const struct rx3_screen_client *c) {
 assert(c && c->pending && c->draw_image && c->hide_text && c->touch);
 if(reject)return 0;claimed=c;return 1;
}
static void release(const struct rx3_screen_client *c){releases++;if(c==claimed)claimed=0;}
static void quiet(const char *s){(void)s;}
static void quiet_number(const char *s,unsigned long n){(void)s;(void)n;}
static const struct rx3_image_service images={.register_bitmap=bitmap,
 .unregister_owner=remove_images,.light_active=light};
static const struct rx3_screen_service screen={.claim=claim,.release=release};
int main(void) {
 struct rx3_services s={.images=&images,.screen=&screen,.log_line=quiet,.log_number=quiet_number};
 assert(rx3_asshole_module.start(&s));assert(registrations==4 && claimed);
 rx3_asshole_module.stop();assert(!claimed && removals==1 && releases==1);
 fail_at=registrations+2;assert(!rx3_asshole_module.start(&s));
 rx3_asshole_module.stop();assert(!claimed && removals==2 && releases==2);
 fail_at=0;reject=1;assert(!rx3_asshole_module.start(&s));
 rx3_asshole_module.stop();assert(!claimed && removals==3);
 reject=0;assert(rx3_asshole_module.start(&s));assert(claimed);
 rx3_asshole_module.stop();return 0;
}
''', ['asshole-mode/rx3_asshole_module.c'])

    def test_tab_loader_reads_only_registered_rows_artwork_and_rejects_missing_assets(self):
        core = MODULES/'core/rx3_core_hook.c'
        source = core.read_text()
        states = source[source.index('#define TAB_IMAGE_BASE'):source.index('#define TAB_ID')]
        halves = source[source.index('#define TAB_STRIP_ROW_BYTES'):source.index('static int load_tab_pixels')]
        self.run_units(r'''
#include <fcntl.h>
#include "core/api/rx3_panel_api.h"
''' + states + r'''
#define STATUS_PANEL 3u
static uint8_t tab_image_pixels[TAB_IMAGE_COUNT][TAB_IMAGE_BYTES],light_tab_image_pixels[TAB_IMAGE_COUNT][TAB_IMAGE_BYTES];
static unsigned light_tab_assets_ready,opened,missing_light,missing_dark;
static const struct rx3_pad_row left={.panel_id=1,.tabs={.selected="l-on",.none="l-off",.alone_selected="l-alone"}};
static const struct rx3_pad_row *rows[4];
static const struct rx3_pad_row *row_for_id(unsigned id){return rows[id];}
static const struct rx3_pad_row *row_for_slot(unsigned slot){return rows[slot+1];}
static const char *configuration(const char *key) {
 if(!strcmp(key,"RX3_TAB_DARK_L_ALONE"))return "alone-dark";
 if(!strcmp(key,"RX3_TAB_LIGHT_L_ALONE"))return missing_light?"":"alone-light";
 if(!strcmp(key,"RX3_TAB_DARK_L_ON"))return "on-dark";
 if(!strcmp(key,"RX3_TAB_LIGHT_L_ON"))return "on-light";
 return 0;
}
static int open_image(const char *path,int flags) {
 assert(flags==O_RDONLY);opened++;
 if(!strcmp(path,"alone-dark"))return missing_dark?-1:4;
 if(!strcmp(path,"alone-light"))return 5;
 if(!strcmp(path,"on-dark"))return 6;
 assert(!strcmp(path,"on-light"));return 7;
}
static int read_stub(int fd,void *out,size_t n){assert(n==18000 || (fd>5 && n==9000));memset(out,fd,n);return 0;}
#define rx3_read_exactly read_stub
static int close_image(int fd){assert(fd>=4 && fd<=7);return 0;}
static void log_line(const char *s){assert(s);}
#define getenv configuration
#define open open_image
#define close close_image
''' + function(core, 'read_tab_file') + function(core, 'read_tab') + '\n' + halves + function(core, 'load_tab_pixels') + r'''
int main(void) {
 assert(load_tab_pixels() && !opened && light_tab_assets_ready);
 rows[1]=&left;
 assert(load_tab_pixels() && opened==4 && light_tab_assets_ready);
 assert(tab_image_pixels[TAB_LEFT_SELECTED][0]==4 && light_tab_image_pixels[TAB_LEFT_SELECTED][0]==5);
 /* The left half lands in the left half of its strip only. */
 assert(tab_image_pixels[TAB_PAIR_LEFT][179]==6 && !tab_image_pixels[TAB_PAIR_LEFT][180]);
 assert(light_tab_image_pixels[TAB_PAIR_LEFT][360]==7);
 for(unsigned i=0;i<TAB_IMAGE_COUNT;i++)
  if(i!=TAB_LEFT_SELECTED && i!=TAB_PAIR_LEFT)assert(!tab_image_pixels[i][0]);
 missing_light=1;assert(load_tab_pixels() && !light_tab_assets_ready && opened==7);
 missing_dark=1;assert(!load_tab_pixels() && opened==8);
 return 0;
}
''', [])

    def test_shell_stages_owned_artwork_and_tracks_generation_without_live_replacement(self):
        import subprocess
        import tempfile
        from tests.test_module_api import HARNESS, MODULE_API
        with tempfile.TemporaryDirectory() as temp:
            root = pathlib.Path(temp)
            package = root/'modules/stems'
            package.mkdir(parents=True)
            dark = package/'example.rgb565'
            light = package/'example-light.rgb565'
            dark.write_bytes(b'dark')
            light.write_bytes(b'light')
            runtime = root/'runtime'
            runtime.mkdir()
            api = root/'module-api.sh'
            api.write_text(MODULE_API.read_text().replace('/mnt/iso/modules/', str(root/'modules')+'/')
                           .replace('/root/pdj/', str(runtime)+'/'))
            body = r'''
rbp_environment_value() {
 case "$1" in
 RX3_TAB_DARK_EXAMPLE) printf %s "$running_dark" ;;
 RX3_TAB_LIGHT_EXAMPLE) printf %s "$running_light" ;;
 esac
}
stage_panel_asset stems example || exit 10
[ "$RUNTIME_STAGE_COUNT" = 2 ] && [ "$NEED_RBP_RESTART" = 1 ] || exit 11
[ ! -e "$RX3_TAB_DARK_EXAMPLE" ] || exit 12
commit_runtime_stage && discard_runtime_stage || exit 13
[ "$(cat "$RX3_TAB_DARK_EXAMPLE")" = dark ] || exit 14
running_dark=$RX3_TAB_DARK_EXAMPLE
running_light=$RX3_TAB_LIGHT_EXAMPLE
NEED_RBP_RESTART=0
stage_panel_asset stems example || exit 15
[ "$RUNTIME_STAGE_COUNT" = 0 ] && [ "$NEED_RBP_RESTART" = 0 ] || exit 16
printf changed > "PACKAGE/example.rgb565"
stage_panel_asset stems example || exit 17
[ "$RUNTIME_STAGE_COUNT" = 1 ] && [ "$NEED_RBP_RESTART" = 1 ] || exit 18
[ "$(cat "$RX3_TAB_DARK_EXAMPLE")" = dark ] || exit 19
discard_runtime_stage
rm "PACKAGE/example-light.rgb565"
stage_panel_asset stems example || exit 20
[ -z "$RX3_TAB_LIGHT_EXAMPLE" ] || exit 21
discard_runtime_stage
rm "PACKAGE/example.rgb565"
if stage_panel_asset stems example; then exit 22; fi
'''.replace('PACKAGE',str(package))
            result = subprocess.run(['sh','-s','--',str(api)],input=HARNESS+body,
                                    capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_KEYSHIFT_FEATURE_H
#define RX3_KEYSHIFT_FEATURE_H
/* KEY SYNC is Key Sync's, and needs Key Match to tell the keys apart. */
static int keyshift_sync_on(const struct rx3_services *services)
{
    return services->module_active("key-sync") && services->module_active("key-match");
}
/* KEY SYNC and KEY MATCH options. Read again on the watcher thread, so a
   choice the DJ makes in Utility applies within one tick. */
static void keyshift_read_settings(void)
{
    const struct rx3_settings_service *settings=framework->settings;
    keyshift_sync_range=keyshift_parse_sync_range(settings->value("key-sync.range"));
    keyshift_sync_harmonic=keyshift_parse_sync_mode(settings->value("key-sync.mode"));
    keyshift_match_rules=rx3_match_rules(settings->value("key-match.rules"));
}
static int keyshift_feature_install(const struct rx3_services *services)
{
    framework=services;
    keyshift_sync_enabled=keyshift_sync_on(services);
    keyshift_read_settings();
    rx3_keyshift_install();
    if(rx3_keyshift_ready()){keyshift_metadata_install();keyshift_effective_install();}
    return rx3_keyshift_ready() && framework->panels->register_row(&keyshift_row);
}
static void keyshift_feature_tick(void)
{
    keyshift_read_settings();
    keyshift_effective_poll();
}
static void keyshift_feature_remove(void)
{
    keyshift_effective_remove();
    keyshift_metadata_remove();
    framework->panels->unregister_row(&keyshift_row);
    if(framework->browse && framework->browse->deck_key) {
        framework->browse->deck_key(0,-1,0);framework->browse->deck_key(1,-1,0);
    }
    rx3_keyshift_remove();
}
static void keyshift_feature_track_will_load(unsigned int deck, void *reader,
                                           const void *track_info)
{
    (void)reader; (void)track_info;
    /* Native metadata can precede PcmReader::load. The native cache
       writers own invalidation when the observer is active. */
    if(keyshift_metadata_active)return;
    if(deck<2)__atomic_store_n(&keyshift_track_key[deck],-1,__ATOMIC_SEQ_CST);
    if(framework->browse && framework->browse->deck_key)framework->browse->deck_key(deck,-1,0);
    __atomic_store_n(&keyshift_refresh_pending,1u,__ATOMIC_SEQ_CST);
}
static void keyshift_feature_track_did_load(unsigned int deck, void *reader,
                                           const void *track_info)
{
    (void)reader; (void)track_info;
    rx3_keyshift_reload(deck);
    if(deck<2 && framework->browse && framework->browse->deck_key)
        framework->browse->deck_key(deck,keyshift_heard_base(deck),0);
    __atomic_store_n(&keyshift_refresh_pending,1u,__ATOMIC_SEQ_CST);
}
#endif

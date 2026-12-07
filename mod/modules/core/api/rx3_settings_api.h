/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_SETTINGS_API_H
#define RX3_SETTINGS_API_H
/* A module's options, as declared in its manifest ("settings"), by key
 * ("key-sync.range"): the choice the DJ made in Utility for a live option,
 * otherwise the value this session started with (the orchestrator has already
 * checked it against the declared choices). Null for an undeclared key.
 * Any thread, no allocation or waiting; the string has process lifetime.
 * Read it from tick() and keep the parsed result: a live change applies
 * within one tick. An option declared "live": false keeps its value until the
 * next insertion of the drive.
 */
struct rx3_settings_service {
    const char *(*value)(const char *key);
};
#endif

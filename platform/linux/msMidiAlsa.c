/*
 * MidiSyncTool - MIDI destination selection and scheduled sending.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 * Licensed under the GNU General Public License v3 - see LICENSE.
 */
// The Linux src/msMidi.c, on SynthLib's timed ALSA sequencer layer. Same API; the reasons are msMidi.c.md's, and
// "// notes §k" refers there.

#include <CoreAudio/HostTime.h>    // SynthLib/platform/linux
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "synthlibLog.h"
#include "synthlibMidiAlsa.h"
#include "synthlibMidiTimedAlsa.h"
#include "msMidi.h"

typedef struct {
    MIDIEndpointRef  endpoint[MS_MIDI_MAX_DEST];
    _Atomic uint32_t address[MS_MIDI_MAX_DEST];    // where it is now: read by a send on the audio thread
    char             name[MS_MIDI_MAX_DEST][MS_MIDI_NAME_LEN];
    _Atomic int      count;                        // notes §1: entries first, count last
} tMsPorts;

static tMsPorts                gOut;
static tMsPorts                gIn;
static _Atomic bool            gReady        = false;
static _Atomic bool            gSetupChanged = false;
static pthread_mutex_t         gRefreshLock  = PTHREAD_MUTEX_INITIALIZER;
static _Atomic MIDIEndpointRef gListeningEnd = 0;    // notes §2
static tMsMidiListener         gListener     = NULL;
static void *                  gListenerUser = NULL;

static void setup_changed(void) {
    atomic_store(&gSetupChanged, true);
}

static void ensure_client(void) {
    if (atomic_load(&gReady) == false) {
        if (synthlib_midi_timed_open("MidiSyncTool", setup_changed)) {
            atomic_store(&gReady, true);
        } else {
            synthlib_log_line("MIDI: the ALSA sequencer could not be opened");
        }
    }
}

static void refresh_ports_locked(tMsPorts * ports, bool inputs, const char * what) {
    uint32_t total = synthlib_midi_alsa_count(inputs);
    int      found = 0;

    for (uint32_t i = 0; (i < total) && (found < MS_MIDI_MAX_DEST); i++) {
        MIDIEndpointRef endpoint                          = synthlib_midi_alsa_endpoint(inputs, i);
        char            name[SYNTHLIB_MIDI_PORT_NAME_MAX] = {0};

        if (endpoint == 0) {
            continue;
        }
        synthlib_midi_port_name(endpoint, name, sizeof(name));

        if (name[0] == '\0') {
            snprintf(name, sizeof(name), "%s %d", what, found);
        }
        ports->endpoint[found] = endpoint;
        atomic_store(&ports->address[found], synthlib_midi_timed_address(endpoint));
        snprintf(ports->name[found], MS_MIDI_NAME_LEN, "%.*s", MS_MIDI_NAME_LEN - 1, name);
        found++;
    }

    atomic_store_explicit(&ports->count, found, memory_order_release);
    synthlib_log_line("MIDI: %d %s(s)", found, what);

    for (int i = 0; i < found; i++) {
        synthlib_log_line("MIDI:   [%d] %s", i, ports->name[i]);
    }
}

void ms_midi_refresh(void) {
    ensure_client();

    if (atomic_load(&gReady) == false) {
        return;
    }
    atomic_store(&gSetupChanged, false);    // before the enumeration, never after: msMidi.c says why
    pthread_mutex_lock(&gRefreshLock);
    refresh_ports_locked(&gOut, false, "destination");
    refresh_ports_locked(&gIn, true, "source");

    if ((atomic_load(&gListeningEnd) != 0) && (ms_midi_listening() < 0)) {
        synthlib_log_line("MIDI: the source being listened to has gone away");
    }
    pthread_mutex_unlock(&gRefreshLock);
}

bool ms_midi_setup_changed(void) {
    return atomic_load(&gSetupChanged);
}

bool ms_midi_refresh_if_changed(void) {
    if (!atomic_load(&gSetupChanged)) {
        return false;
    }
    ms_midi_refresh();
    return true;
}

static int port_count(tMsPorts * ports) {
    return atomic_load_explicit(&ports->count, memory_order_acquire);
}

static void port_name(tMsPorts * ports, int index, char * out, unsigned long len) {
    if ((out != NULL) && (len > 0)) {
        snprintf(out, len, "%s", ((index < 0) || (index >= port_count(ports))) ? "None" : ports->name[index]);
    }
}

static int port_index(tMsPorts * ports, const char * name) {
    int count = port_count(ports);

    if ((name == NULL) || (name[0] == '\0')) {
        return -1;
    }

    for (int i = 0; i < count; i++) {
        if (strcmp(ports->name[i], name) == 0) {
            return i;
        }
    }

    return -1;
}

int ms_midi_count(void) {
    return port_count(&gOut);
}

void ms_midi_name(int index, char * out, unsigned long len) {
    port_name(&gOut, index, out, len);
}

int ms_midi_index_for_name(const char * name) {
    return port_index(&gOut, name);
}

int ms_midi_source_count(void) {
    return port_count(&gIn);
}

void ms_midi_source_name(int index, char * out, unsigned long len) {
    port_name(&gIn, index, out, len);
}

int ms_midi_source_index_for_name(const char * name) {
    return port_index(&gIn, name);
}

// ---- listening ---------------------------------------------------------------------------------

void ms_midi_set_listener(tMsMidiListener listener, void * user) {
    gListener     = listener;
    gListenerUser = user;
}

static void receive(uint8_t status, uint64_t hostTime) {
    if (gListener != NULL) {
        gListener(status, hostTime, gListenerUser);
    }
}

static bool listen_now(int index) {
    ensure_client();

    if (atomic_load(&gReady) == false) {
        return false;
    }
    atomic_store(&gListeningEnd, (MIDIEndpointRef)0);

    if ((index < 0) || (index >= port_count(&gIn))) {
        synthlib_midi_timed_listen(0, NULL);
        synthlib_log_line("MIDI: listening to nothing");
        return true;
    }
    MIDIEndpointRef endpoint = gIn.endpoint[index];    // read once: a rebuild can move this slot

    if (!synthlib_midi_timed_listen(synthlib_midi_timed_address(endpoint), receive)) {
        synthlib_log_line("MIDI: could not connect to source <%d> %s", index, gIn.name[index]);
        return false;
    }
    atomic_store(&gListeningEnd, endpoint);
    synthlib_log_line("MIDI: listening to <%d> %s", index, gIn.name[index]);
    return true;
}

// notes §10
#define MS_LISTEN_NONE_PENDING    (INT_MIN)

static pthread_mutex_t gListenLock    = PTHREAD_MUTEX_INITIALIZER;
static _Atomic int     gListenRequest = MS_LISTEN_NONE_PENDING;

static void listen_worker(void) {
    pthread_mutex_lock(&gListenLock);
    int index = atomic_exchange(&gListenRequest, MS_LISTEN_NONE_PENDING);

    if (index != MS_LISTEN_NONE_PENDING) {
        listen_now(index);
    }
    pthread_mutex_unlock(&gListenLock);
}

bool ms_midi_listen(int index) {
    pthread_mutex_lock(&gListenLock);
    atomic_store(&gListenRequest, MS_LISTEN_NONE_PENDING);   // a queued request must not undo this one
    bool connected = listen_now(index);

    pthread_mutex_unlock(&gListenLock);
    return connected;
}

void ms_midi_listen_later(int index) {
    atomic_store(&gListenRequest, index);
    synthlib_midi_timed_defer(listen_worker);
}

// notes §7
int ms_midi_listening(void) {
    MIDIEndpointRef endpoint = atomic_load(&gListeningEnd);
    int             count    = port_count(&gIn);

    for (int i = 0; (endpoint != 0) && (i < count); i++) {
        if (gIn.endpoint[i] == endpoint) {
            return i;
        }
    }

    return -1;
}

static _Atomic double gOffsetMs = 0.0;

void ms_midi_set_offset_ms(double offsetMs) {
    atomic_store(&gOffsetMs, offsetMs);
}

double ms_midi_offset_ms(void) {
    return atomic_load(&gOffsetMs);
}

bool ms_midi_send_at(int index, const uint8_t * data, uint32_t length, uint64_t hostTime) {
    if ((atomic_load(&gReady) == false) || (index < 0) || (index >= port_count(&gOut))) {
        return false;
    }

    // notes §8
    if (hostTime != 0) {
        double   offsetMs = atomic_load(&gOffsetMs);
        uint64_t shift    = AudioConvertNanosToHostTime((uint64_t)(fabs(offsetMs) * 1.0e6));

        if (offsetMs < 0.0) {
            // notes §9
            uint64_t now = AudioGetCurrentHostTime();

            hostTime = ((hostTime > shift) && ((hostTime - shift) > now)) ? (hostTime - shift) : now;
        } else if (offsetMs > 0.0) {
            hostTime += shift;
        }
    }
    return synthlib_midi_timed_send(atomic_load(&gOut.address[index]), data, length, hostTime);
}

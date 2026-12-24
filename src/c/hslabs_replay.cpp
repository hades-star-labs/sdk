// The C API's replay (hslabs.h): Client::RecordReplay, ReadReplay and ReadReplayNow.
#include "capi_client.hpp"

#include <exception>
#include <optional>
#include <string>

struct hslabs_replay {
    hslabs::Replay Replay;
};

extern "C" {

void hslabs_record_replay(hslabs_client *handle, int on, double keep_seconds) {
    if (!handle) return;
    try {
        handle->Self->RecordReplay(on != 0, keep_seconds);
    } catch (const std::exception &) {  // NOLINT(bugprone-empty-catch): a C caller cannot take an exception
    }
}

hslabs_result hslabs_read_replay(hslabs_client *handle, hslabs_replay **replay) {
    if (replay) *replay = nullptr;
    if (!handle || !replay) return HSLABS_NOT_FOUND;
    try {
        std::optional<hslabs::Replay> read = handle->Self->ReadReplay();
        if (!read) return HSLABS_NOT_FOUND;
        *replay = new hslabs_replay{std::move(*read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

hslabs_result hslabs_read_replay_now(hslabs_client *handle, hslabs_replay **replay) {
    if (replay) *replay = nullptr;
    if (!handle || !replay) return HSLABS_NO_STAR;
    try {
        std::optional<hslabs::Replay> read = handle->Self->ReadReplayNow();
        if (!read) return HSLABS_NO_STAR;
        *replay = new hslabs_replay{std::move(*read)};
        return HSLABS_OK;
    } catch (const std::exception &) {
        return HSLABS_FAILED;
    }
}

void hslabs_free_replay(hslabs_replay *replay) { delete replay; }

void hslabs_replay_info(const hslabs_replay *replay, int64_t *star, double *clock) {
    if (star) *star = replay ? replay->Replay.Star : 0;
    if (clock) *clock = replay ? replay->Replay.Clock : 0;
}

const char *hslabs_replay_json(const hslabs_replay *replay) { return replay ? replay->Replay.Json.c_str() : ""; }

}  // extern "C"

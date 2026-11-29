#pragma once
#include <cstddef>

namespace dvbstreamer5::ca::newcamd {
// Caller owns service lock. Finish queued lanes under their original key.
template<class Slot>
void clearPendingCw(Slot& slot) noexcept {
    slot.pendingValid = false;
    slot.pendingEcmMode = 0;
    slot.pendingCw.fill(0);
}
template<class Slot, class Drain, class Install>
bool activatePendingCw(Slot& slot, std::size_t& queued,
                       Drain&& drain, Install&& install) {
    if (!slot.pendingValid) return false;
    if (queued != 0) {
        drain();
        if (queued != 0) return false;
    }
    install(slot.pendingEcmMode, slot.pendingCw.data());
    clearPendingCw(slot);
    return true;
}
// A later direct install supersedes any older staged key for that parity.
template<class Slot, class Install, class Bytes>
void installSupersedingCw(Slot& slot, unsigned char mode, const Bytes* bytes,
                          Install&& install) {
    install(mode, bytes);
    clearPendingCw(slot);
}
// A missing reply half must not replace installed state.
template<class Install>
bool applyNonemptyReply(bool absent, Install&& install) {
    if (absent) return false;
    install();
    return true;
}
} // namespace dvbstreamer5::ca::newcamd

#ifndef SSX3_HOST_FRAME_GAMMA_H
#define SSX3_HOST_FRAME_GAMMA_H
#include <stdint.h>
/* Per-window native SOFTWARE output LUT. All768 bytes are copied into the
 * actual owned future presentation path; this is no hardware/display gamma,
 * GPU effect, physical light, current pixel, frame or scanout certificate.
 * R/G/B tables index each corresponding incoming8-bit channel; alpha is kept.
 * Install requires a real live shown window and quiescent presentation.
 * Stable original receipt pins same owner/window against resize/destruction.
 * Current is PURE, creator-serialized, no getter/SDK/lock; caller preserves
 * owner, original slot and valid disjoint bytes until positive release.
 * Release consumes only the loan; installed LUT persists for future output.
 * Later install permits genuine identical cached LUT only for same window.
 * No identity assumption or global SDL gamma/hint/driver operation. */
struct ssx3_frame_gamma_receipt {
 const void *owner,*original_slot,*window_native;
 uint64_t owner_generation,installation_generation,lease_generation;
 uint32_t window_id,software_lut_committed,cache_reused;
 unsigned char bytes768[768];
};
#endif

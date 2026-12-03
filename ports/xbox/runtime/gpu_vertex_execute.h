#ifndef SSX3_GPU_VERTEX_EXECUTE_H
#define SSX3_GPU_VERTEX_EXECUTE_H
#include <stdint.h>
#include "gpu_draw_contract.h"

#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_VERTEX_NV2A_CPU_11152557 1u
#define SSX3_GPU_VERTEX_NV2A_CPU_RCC_FINITE_V2 2u
#define SSX3_GPU_VERTEX_NV2A_CPU_RSQ_FINITE_V3 3u
typedef struct ssx3_gpu_vertex_context ssx3_gpu_vertex_context;
enum ssx3_gpu_vertex_status {
    SSX3_GPU_VERTEX_OK, SSX3_GPU_VERTEX_ARGUMENT, SSX3_GPU_VERTEX_NOMEM,
    SSX3_GPU_VERTEX_BUSY, SSX3_GPU_VERTEX_LEASE, SSX3_GPU_VERTEX_PROFILE,
    SSX3_GPU_VERTEX_PROGRAM, SSX3_GPU_VERTEX_OPCODE, SSX3_GPU_VERTEX_REGISTER,
    SSX3_GPU_VERTEX_INPUT, SSX3_GPU_VERTEX_OUTPUT, SSX3_GPU_VERTEX_NONFINITE,
    SSX3_GPU_VERTEX_DESTINATION, SSX3_GPU_VERTEX_DOMAIN
};
struct ssx3_gpu_vertex_options { unsigned profile; uint32_t required_output_mask; };
struct ssx3_gpu_vertex_result {
    uint64_t source_generation, program_identity, snapshot_id;
    uint32_t vertex, executed_steps, input_mask;
    float output[13][4], context[192][4];
    unsigned char output_written[13], context_written[192];
};
struct ssx3_gpu_vertex_error {
    enum ssx3_gpu_vertex_status status;
    uint32_t step, opcode, program_word1;
    /* UINT32_MAX step means non-instruction failure. opcode is raw MAC/ILU
     * field before parse or generic decoded enum afterward; exact word1 binds
     * both packed fields for unambiguous bounded diagnostics. */
};
/* Dormant native interpreter adapter. Creates an exact private retained draw
 * lease in heap storage, never uses mutable title renderer/shader globals.
 * Legacy snapshots may have a catalogue contract; runtime snapshots contain actual caller bytes.
 * Creates a context ONLY, not acceptance of its program. Caller must prepare
 * (or execute, which prepares automatically) and destroy even after rejection.
 * Original context** slot remains valid at the same address, unchanged until
 * destruction; copied pointer slots cannot destroy. Native inputs/outputs and
 * pool/context lifetime are trusted valid/disjoint storage. No guest/frame or
 * original workload admission. */
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_create(ssx3_gpu_vertex_context **out,
    ssx3_gpu_draw_owner *,const struct ssx3_gpu_draw_snapshot *,
    const struct ssx3_gpu_vertex_options *);
/* Bounded <=136 instructions, exact final marker at the end; MAC MOV..SGE,
 * ILU MOV, and NOP only. ARL/relative addressing/transcendentals denied without
 * repairing the borrowed parser. Prechecks protect its unsafe opcode table.
 * Full192 copied constants, finite values, complete F32LE four-lane input
 * attributes for each decoded required input and initialized register read lanes are
 * required. Required output registers must have all four lanes written.
 * Position0 is mandatory; reserved output1/2 unavailable. */
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_prepare(ssx3_gpu_vertex_context *);
/* Opt-in profile2 additionally admits ONLY upstream RCC. Its resolved scalar
 * input is checked against PRE-step state, including swizzle/negation/R12 alias,
 * finite in[2^-16,2^16]. DOMAIN rejects before either paired operation executes.
 * Same initialized-lane, masks, bounds and relative-address rejection. Default
 * profile1 remains MAC MOV..SGE/ILU MOV only. No RSQ/RCP/clamp-edge/hardware
 * approximation admission. Upstream reciprocal executes unchanged; this finite
 * interior domain is explicit native policy, not original uniform/state proof. */
/* Explicit profile3 additionally admits upstream RSQ with the same PRE-step
 * positive finite [2^-32,2^32] scalar domain (RCC unchanged). Negative/zero/overflow/clamp-edge
 * behavior remains denied; profiles1/2 unchanged. Pinned upstream fabs/sqrt
 * primitive executes unchanged, no Xbox numerical-equivalence claim. */
/* Copies attributes using the registered retained lease, initializes banks
 * through pinned upstream initializer, and computes via nv2a_vsh_emu_apply.
 * Arithmetic/swizzles/paired-operation ordering are upstream, not copied here.
 * Every vertex starts with a fresh private context bank: context writes are
 * returned, never persisted into the immutable snapshot or another vertex.
 * Nonfinite input/intermediate/output rejects. Zero untouched bank lanes are
 * explicit upstream initialization, NOT written GPU output; masks distinguish
 * them. No fast-math/FMA qualification or console numerical equivalence claim.
 * Failure preserves every byte of result. result must be native writable
 * storage disjoint from owner/context/lease and all immutable snapshot buffers.
 * Direct result construction is transactional; no raster/render/completion. */
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_execute(ssx3_gpu_vertex_context *,
    uint32_t vertex,struct ssx3_gpu_vertex_result *result);
/* Synchronous runtime execution over an already-owned immutable snapshot.
 * Lane masks use NV2A XYZW bits 8,4,2,1; unavailable lanes remain unknown.
 * Program words are little-endian Source words. No caller storage is retained.
 * Supports the bounded MOV/ADD/MUL/MAD/DP4 and finite RCC subset; rejects
 * unsupported operations, relative addressing or context writes. */
struct ssx3_gpu_vertex_runtime_input {
 const unsigned char *program;size_t program_bytes;
 const float (*inputs)[4];const unsigned char *input_known;
 const float (*constants)[4];const unsigned char *constant_known;
};
struct ssx3_gpu_vertex_runtime_result {
 float output[13][4];unsigned char output_written[13];
 /* Last oFog write; highest selected XYZW mask lane supplies its scalar. */
 float fog_scalar;unsigned char fog_written;
};
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_execute_runtime(
 const struct ssx3_gpu_vertex_runtime_input *,struct ssx3_gpu_vertex_runtime_result *,
 struct ssx3_gpu_vertex_error *);
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_last_error(ssx3_gpu_vertex_context *,
    struct ssx3_gpu_vertex_error *out);
/* Context lock serializes prepare/execute/error/destroy, with BUSY on contention.
 * Exact draw release may also return BUSY; retain the live context and retry
 * after caller quiescence. No stack lease can escape a failed rollback. Caller
 * quiesces ALL current/future calls before successful destruction and never
 * calls through a freed pointer. Clears exact original context slot on success.
 * Context destruction releases its native lease, not the snapshot's owner. */
enum ssx3_gpu_vertex_status ssx3_gpu_vertex_destroy(ssx3_gpu_vertex_context **);

#ifdef __cplusplus
}
#endif
#endif

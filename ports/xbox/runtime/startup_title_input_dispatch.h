#ifndef SSX3_STARTUP_TITLE_INPUT_DISPATCH_H
#define SSX3_STARTUP_TITLE_INPUT_DISPATCH_H
#include "startup_title_input_backend.h"
#define SSX3_TITLE_INPUT_DISPATCH_V1 1u
typedef struct ssx3_startup_title_input_dispatch ssx3_startup_title_input_dispatch;
typedef enum {SSX3_INPUT_DISPATCH_OK=0,SSX3_INPUT_DISPATCH_ARGUMENT,
 SSX3_INPUT_DISPATCH_THREAD,SSX3_INPUT_DISPATCH_STATE,SSX3_INPUT_DISPATCH_BUSY,
 SSX3_INPUT_DISPATCH_SOURCE,SSX3_INPUT_DISPATCH_FOCUS,SSX3_INPUT_DISPATCH_STALE,
 SSX3_INPUT_DISPATCH_PENDING,SSX3_INPUT_DISPATCH_TIMEOUT,SSX3_INPUT_DISPATCH_NATIVE,
 SSX3_INPUT_DISPATCH_BACKEND,SSX3_INPUT_DISPATCH_LIMIT} ssx3_input_dispatch_code;
typedef struct {ssx3_input_dispatch_code code;int native_error;
 ssx3_title_input_outcome backend;uint32_t consumed;} ssx3_input_dispatch_outcome;
typedef enum {SSX3_INPUT_DISPATCH_CATALOG=1,SSX3_INPUT_DISPATCH_OPEN,
 SSX3_INPUT_DISPATCH_CLOSE,SSX3_INPUT_DISPATCH_REPORT,SSX3_INPUT_DISPATCH_ZERO_FEEDBACK} ssx3_input_dispatch_operation;
/* Exact actual native-library entry on the callback actor. Values do not own
 * source memory or prove an entry: authenticate must bind original_entry to
 * the actual original observer slot, source manager/input owner and cycle.
 * Callback037F/DF0 is distinct from parent003F/creator MAIN. */
typedef struct {uint32_t target,return_address,esp,tib,raw_cw,df;
 uint64_t cycle,entry_sequence;const void *original_entry;
 ssx3_input_dispatch_operation operation;
 uint32_t type,index,slot,polling,handle;} ssx3_input_dispatch_request;
typedef struct {const ssx3_startup_title_input_dispatch *owner;
 uint64_t generation,lease;} ssx3_input_dispatch_source;
typedef struct {const ssx3_startup_title_input_dispatch *owner;
 uint64_t generation,serial;} ssx3_input_dispatch_ticket;
/* Borrowed original producer slot. The actual owned-window producer and its
 * native event/focus receipt stay retained until replacement or destroy.
 * validate_focus must reject copied/stale slots and authenticate real window
 * generation/id plus event epoch; a caller Boolean cannot grant focus. */
typedef struct {const void *owner,*original_slot;uint64_t generation,epoch;
 uint32_t window_id,focused;} ssx3_input_dispatch_focus;
typedef enum {SSX3_INPUT_DISPATCH_BIND=1,SSX3_INPUT_DISPATCH_SUBMIT,
 SSX3_INPUT_DISPATCH_SERVICE,SSX3_INPUT_DISPATCH_DELIVER,
 SSX3_INPUT_DISPATCH_UNBIND} ssx3_input_dispatch_auth;
typedef struct {
 /* PURE cached provider checks, no locks/getters/SDK/source effects. BIND,
  * SUBMIT, DELIVER and UNBIND run on source actor OUTSIDE source hooks.
  * SERVICE runs on MAIN and validates cached original pending source entry,
  * real blocked source/quiet lifetime and same owner/lease; no source TLS read.
  * Neither a copied tuple nor thread ID alone authenticates source state. */
 int (*authenticate)(void *,ssx3_input_dispatch_auth,
  const ssx3_input_dispatch_source *,const ssx3_input_dispatch_request *);
 int (*validate_focus)(void *,const ssx3_input_dispatch_focus *);
 /* MAIN only, outside hooks: actual source actor joined/quiescent, no active
  * hooks/publication/raw readers and remaining original slots may be revoked.
  * Does not cancel a guest callback, manufacture RETURN or reclaim its owners. */
 int (*source_quiescent)(void *);
 void *opaque;
} ssx3_input_dispatch_callbacks;
typedef struct {uint64_t serial,focus_epoch,backend_operations;
 ssx3_input_dispatch_request request;ssx3_input_dispatch_code dispatch_code;
 ssx3_title_input_outcome backend;uint32_t operation_executed,source_waiter_observed;
 ssx3_title_input_catalog catalog;uint32_t handle,report_bytes;
 unsigned char report[SSX3_TITLE_INPUT_REPORT_BYTES];
 ssx3_title_input_receipt receipt;} ssx3_input_dispatch_result;
typedef struct {const ssx3_input_dispatch_result *value;
 const ssx3_startup_title_input_dispatch *owner;uint64_t generation,lease;}
 ssx3_input_dispatch_view;
typedef struct {uint64_t requests,backend_operations,replies,deliveries,
 focus_epoch;uint32_t focused,bound,pending,held,quiesced,source_waiters;}
 ssx3_input_dispatch_info;
/* Create on actual process MAIN (gettid==pid), same SDL creator as the already
 * initialized borrowed backend. Exclusive backend transport claim prevents
 * direct mutable API calls and backend destroy while dispatcher lives. Owner
 * pointer may be retained on partial native failure; destroy after quiescence.
 * Starts unfocused, revoking any old backend focus; no physical/input grant. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_create(
 ssx3_startup_title_input_dispatch **,ssx3_startup_title_input_backend *,
 const ssx3_input_dispatch_callbacks *);
/* Explicit existing-backend-creator variant for the bounded postinit SOURCE
 * service. The backend authenticates its original SDL creator during the
 * exclusive claim; this never adopts or transfers backend ownership. Every
 * subsequent creator API requires that exact pthread. Starts and stays
 * unfocused: focus(), focus_refresh() (before sampling), and focus_detach()
 * refuse STATE. Catalog/open/close/report preserve actual native outcomes;
 * neither an ACK nor this policy manufactures guest success or neutral input.
 * Retained partial owners and actual stopped-source cleanup follow create(). */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_create_on_backend_creator(
 ssx3_startup_title_input_dispatch **,ssx3_startup_title_input_backend *,
 const ssx3_input_dispatch_callbacks *);
/* MAIN real own-window receipt only. Serialized with service/publication.
 * Every accepted receipt revokes older report views; gain needs a NEW poll.
 * Loss never substitutes neutral bytes or reports a successful old sample. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_focus(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_focus *);
/* Creator MAIN serialized producer refresh. Callback runs under dispatch
 * publication lock and must perform only its actual owned-window sampling,
 * returning its original immutable focus slot. No dispatcher API/getter or
 * lock reentry. Failure withdraws native focus0 before SOURCE can publish.
 * Existing focus() remains explicit authenticated receipt policy; production
 * SDK focus sampling must use refresh to serialize sampling with publication. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_focus_refresh(
 ssx3_startup_title_input_dispatch *,
 ssx3_input_dispatch_outcome (*sample)(void *,const ssx3_input_dispatch_focus **),void *);
/* Exact original producer-slot detach; actual native focus0 and epoch revoke,
 * then clears borrowed producer pointer. No invented OS/event receipt. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_focus_detach(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_focus *);
/* Exactly one distinct source pthread and one in-flight original request.
 * Original caller slots stay valid/stable/disjoint until release/unbind.
 * bind, submit, wait/take, deliver, release, unbind are OUTSIDE source hooks.
 * Caller retains actual source parent/context/cycle while pending/held. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_bind(
 ssx3_startup_title_input_dispatch *,ssx3_input_dispatch_source *);
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_submit(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_source *,
 const ssx3_input_dispatch_request *,ssx3_input_dispatch_ticket *);
/* Creator nonblocking pump: did_work=0 only for actual no pending request.
 * BUSY preserves out, including when SOURCE has not entered the actual native
 * condvar wait. A real waiter1 precedes all backend effects; no fake suspension.
 * All catalog/open/close/report SDL effects happen here, on the exact creator
 * (MAIN for create(), original backend creator for the explicit variant).
 * Backend/native source failures are retained in the typed result; an ACK is
 * transport completion, never guest success, original RETURN or hardware ACK. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_service(
 ssx3_startup_title_input_dispatch *,uint32_t *did_work);
/* Source actual condvar wait, monotonic timeout0..60000ms. Timeout leaves real
 * request/owners pending; no cancellation or fake result. Repeated wait after
 * timeout may take the eventual same ACK. No provider/getter in PURE hooks. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_take(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_source *,
 const ssx3_input_dispatch_ticket *,uint32_t,ssx3_input_dispatch_view *);
/* PURE atomic cached original-slot check; no mutex/provider/SDK/guest reads.
 * report_access additionally requires actual successful22B report and current
 * authenticated focused epoch. Copied/tampered/stale views fail. Owner and
 * original slots stay live; destroy requires joined readers. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_validate_view(
 const ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_view *,uint32_t report_access);
/* Source publication rendezvous: takes the native serialization lock, checks
 * exact current entry/epoch/result, then invokes nonblocking MAIN-owned native
 * ABI/output completion callback on SOURCE. Callback must preflight output,
 * preserve callback037F ABI and use PURE cached observers only. No waits,
 * backend/getters, dispatcher APIs or reentry. MAIN focus/service cannot race
 * publication. Nonzero means caller proved actual native completion; zero
 * preserves held result/actual effects and reports SOURCE (no rollback).
 * No source RAM/CPU or strict completion is implemented by this module. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_deliver(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_source *,
 const ssx3_input_dispatch_ticket *,const ssx3_input_dispatch_view *,
 int (*publish)(void *,const ssx3_input_dispatch_result *),void *);
/* Source retires original result/ticket after real consume OR explicit abort;
 * abort does not undo native catalog/open/close/poll effects or guest state. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_release(
 ssx3_startup_title_input_dispatch *,const ssx3_input_dispatch_source *,
 ssx3_input_dispatch_ticket *,ssx3_input_dispatch_view *);
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_unbind(
 ssx3_startup_title_input_dispatch *,ssx3_input_dispatch_source *);
/* MAIN only after actual provider-certified source quiescence. Invalidates
 * original source/view/ticket registries without touching dead caller memory.
 * Backend effects/resources remain real and borrowed; no hidden close/reset. */
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_quiesce(
 ssx3_startup_title_input_dispatch *);
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_get_info(
 ssx3_startup_title_input_dispatch *,ssx3_input_dispatch_info *);
ssx3_input_dispatch_outcome ssx3_startup_title_input_dispatch_destroy(
 ssx3_startup_title_input_dispatch **);
#endif

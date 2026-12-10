/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_FTP_CLIENT_H
#define VFTP_CORE_FTP_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "core/ftp/ftp.h"
#include "core/listing.h"
#include "core/path.h"
#include "core/reply.h"
#include "platform/clock.h"
#include "platform/fs.h"
#include "platform/net.h"

/*
 * Passive FTP client. One machine drives connect, login, browsing, and one
 * transfer at a time. It owns the client session state; the caller owns the
 * queue and the UI. Every completion is reported through one event callback.
 *
 * The machine never blocks on a file body: a tick reads or writes a bounded
 * chunk. The worker calls tick when the control or data socket is ready and at
 * least once per deadline check.
 */

typedef enum {
    FTP_CLIENT_IDLE = 0,
    FTP_CLIENT_RESOLVING,
    FTP_CLIENT_CONNECTING,
    FTP_CLIENT_GREETING,
    FTP_CLIENT_LOGGING_IN,
    FTP_CLIENT_READY,
    FTP_CLIENT_LISTING,
    FTP_CLIENT_TRANSFERRING,
    FTP_CLIENT_STALLED,
    FTP_CLIENT_LOST,
    FTP_CLIENT_FAILED
} FtpClientState;

typedef enum {
    FTP_CLIENT_OP_CONNECT = 0,
    FTP_CLIENT_OP_LIST,
    FTP_CLIENT_OP_NLST,
    FTP_CLIENT_OP_CWD,
    FTP_CLIENT_OP_DOWNLOAD,
    FTP_CLIENT_OP_UPLOAD,
    FTP_CLIENT_OP_MKDIR,
    FTP_CLIENT_OP_RENAME,
    FTP_CLIENT_OP_DELETE,
    FTP_CLIENT_OP_RMDIR,
    FTP_CLIENT_OP_STAT,
    FTP_CLIENT_OP_QUIT
} FtpClientOperation;

typedef enum {
    FTP_CLIENT_EVENT_STATE = 0,
    FTP_CLIENT_EVENT_LISTING_BEGIN,
    FTP_CLIENT_EVENT_LISTING_ROW,
    FTP_CLIENT_EVENT_LISTING_END,
    FTP_CLIENT_EVENT_PROGRESS,
    FTP_CLIENT_EVENT_OPERATION_DONE
} FtpClientEventKind;

/*
 * Event fields are valid for the duration of the callback. `detail` is the
 * server reply text for a server-class failure, or a short mapped reason; it is
 * for the card footer, never for the session log.
 *
 * OPERATION_DONE is emitted before the operation slot is released, so a caller
 * must not start the next operation from inside the callback; defer it to the
 * next tick.
 */
typedef struct {
    FtpClientEventKind kind;
    FtpClientState state;
    FtpDataState data_state;
    FtpStage stage;
    FtpCause cause;
    NetResult net; /* raw network result for resolve/connect failures */
    NetAddress peer; /* resolved address, valid from CONNECTING onward */
    FtpClientOperation operation;
    int ok;
    /* U10: the final reply's code, so a refused write can be classified as a
     * permission refusal (550-class) without parsing the detail text. 0 when
     * no reply was read. */
    int reply_code;
    const char *path;
    const char *detail;
    const ListingEntry *row;
    uint64_t bytes;
    uint64_t total;
    int total_known;
    /* FTP_CLIENT_OP_STAT: MLST result. `ok` is 1 for a successful query,
     * including "does not exist" and "unsupported". */
    int exists;
    int is_dir;
    int unsupported;
    uint64_t file_size;
    int file_size_known;
    /* MLST `modify` (KTD6): the editor's stale check keeps both facts when the
     * server reports them; SIZE leaves the mtime unknown. */
    uint32_t file_mtime;
    int file_mtime_known;
    /* The current folder's write-capability facts, from the MLSD cdir/pdir row
     * or the MLST answer (R18). `perm_known` is 0 when the server reported no
     * perm facts; an unknown folder stays enabled. */
    int perm_known;
    uint8_t perm_mask;
    /* The transfer ended without its final reply but the file is complete and
     * stays at its destination. Only a download can set this. */
    int file_kept;
    /*
     * KTD6: a download's just-received bytes on a PROGRESS event, so the
     * worker can mirror a remote preview without reading the growing spool.
     * The pointer is valid only inside the callback; `data_len` is 0 on every
     * other event and on the upload side.
     */
    const unsigned char *data;
    size_t data_len;
} FtpClientEvent;

typedef void (*FtpClientEventFn)(void *ctx, const FtpClientEvent *event);

typedef struct {
    const char *host;
    uint16_t port;
    int anonymous;
    const char *username;
    const char *password;
} FtpClientLogin;

typedef struct {
    const char *remote_path;
    const char *local_path;
    /* A listing size hint for downloads; 0 means unknown. */
    uint64_t total;
    int total_known;
} FtpClientTransfer;

typedef enum {
    FTP_CLIENT_OK = 0,
    FTP_CLIENT_BUSY,
    FTP_CLIENT_INVALID,
    FTP_CLIENT_NOT_CONNECTED,
    FTP_CLIENT_DENIED,
    /* The transfer was accepted but its local file could not be opened. The
     * client is back in READY and reported no operation-done event; the worker
     * owns the failure terminal. */
    FTP_CLIENT_LOCAL_FAILED
} FtpClientResult;

typedef struct FtpClient FtpClient;

FtpClient *ftp_client_create(NetPort *net, FsPort *fs, ClockPort *clock,
                             FtpClientEventFn emit, void *emit_ctx);
void ftp_client_destroy(FtpClient *client);
/* The detail of the last failure, valid until the next operation. */
const char *ftp_client_last_detail(const FtpClient *client);

FtpClientResult ftp_client_connect(FtpClient *client,
                                   const FtpClientLogin *login);
/* U2/R4: the first listing after the next connect starts at this path. An
 * empty path keeps the login folder. The value is consumed by the connect. */
void ftp_client_set_start_path(FtpClient *client, const char *path);
FtpClientResult ftp_client_list(FtpClient *client, const char *path);
FtpClientResult ftp_client_nlst(FtpClient *client, const char *path);
FtpClientResult ftp_client_cwd(FtpClient *client, const char *path);
FtpClientResult ftp_client_download(FtpClient *client,
                                    const FtpClientTransfer *transfer,
                                    PathRisk *out_risk);
FtpClientResult ftp_client_upload(FtpClient *client,
                                  const FtpClientTransfer *transfer);
FtpClientResult ftp_client_mkdir(FtpClient *client, const char *path);
FtpClientResult ftp_client_rename(FtpClient *client, const char *from,
                                  const char *to);
FtpClientResult ftp_client_delete(FtpClient *client, const char *path);
FtpClientResult ftp_client_rmdir(FtpClient *client, const char *path);
/* MLST: a successful query reports exists/type/size; 500/501/502/504 reports
 * unsupported. The op result is OK in both cases; check the event. */
FtpClientResult ftp_client_mlst(FtpClient *client, const char *path);
/* SIZE: a 213 reports exists and the size, 550 reports missing, and
 * 500/501/502/504 reports unsupported. Used when MLST is unavailable. */
FtpClientResult ftp_client_size(FtpClient *client, const char *path);
FtpClientResult ftp_client_quit(FtpClient *client);
/* Close the session immediately, without a QUIT round trip or a session-lost
 * event. The machine returns to IDLE. */
FtpClientResult ftp_client_disconnect(FtpClient *client);
/* Cancels the listing or transfer in flight; the session survives. */
FtpClientResult ftp_client_cancel(FtpClient *client);

/* `wait_ms` bounds the socket wait; pass 0 while a local job needs the slice. */
void ftp_client_tick(FtpClient *client, unsigned wait_ms);

FtpClientState ftp_client_state(const FtpClient *client);
FtpDataState ftp_client_data_state(const FtpClient *client);
FtpStage ftp_client_stage(const FtpClient *client);
const char *ftp_client_cwd_text(const FtpClient *client);
const Reply *ftp_client_last_reply(const FtpClient *client);
int ftp_client_has_mlsd(const FtpClient *client);
int ftp_client_busy(const FtpClient *client);

#endif

# AI Studio FTP integration contract — Dynamic Media boundary

**Status:** Handoff contract only. FTP networking, authentication, remote enumeration, streaming and cache baking belong to AI Studio, not the Dynamic Media native C17 application.

## Ownership

AI Studio owns:
- FTP/FTPS server connections, authentication, credential storage and refresh.
- Remote directory enumeration, file metadata and Explorer/client drag-transfer integration.
- Short-lived stream sampling and conversion into local preview-cache artifacts.
- Retry, reconnect, cancellation, network timeout and remote-server error handling.
- Any registered URI handler or IPC bridge that allows Windows Explorer or Dynamic Media to hand a remote item to the AI Studio FTP client.

Dynamic Media owns:
- Displaying local cached preview files through its existing preview and thumbnail pipeline.
- Treating a cache artifact as a temporary preview, not as a replacement for the remote source.
- Showing the remote display name and source identity when supplied by the AI Studio integration.
- Opening the locally cached preview with the existing QuickLook handoff when appropriate.

Dynamic Media must not grow a second FTP implementation or store FTP passwords in its settings database.

## Preferred handoff

Prefer a local cached preview path over asking Dynamic Media to stream a remote FTP URL itself. The future handoff payload should contain:

| Field | Meaning |
|---|---|
| \`source_uri\` | Credential-free remote URI, e.g. \`ftp://host/path/file.ext\` |
| \`connection_ref\` | Opaque identifier resolved only by AI Studio's credential store |
| \`display_name\` | User-facing remote filename |
| \`cache_path\` | Local, readable temporary preview file produced by AI Studio |
| \`media_kind\` / \`mime_type\` | Best-effort media classification |
| \`content_length\` | Remote or cached byte size when known |
| \`content_hash\` | Optional hash of the cached artifact |
| \`captured_at\` / \`expires_at\` | Cache freshness metadata |
| \`preview_duration_ms\` | Duration represented by a short audio/video sample |
| \`is_preview_cache\` | Explicit marker that this is a preview derivative, not the complete source |

If an item is handed off before a local preview exists, include the credential-free URI and opaque \`connection_ref\`; AI Studio remains responsible for fetching and baking the preview before it is passed to Dynamic Media.

## Audio preview cache

The requested audio cache is deliberately a small audition derivative, not an archive-quality copy. AI Studio can sample a few seconds and encode a low-bitrate, short-duration local preview. The cache should include enough metadata to identify the source and expire/rebuild it when the remote file changes. Dynamic Media can play the local derivative through its current FFmpeg/WASAPI preview service and apply the local Inspector loop setting. Looping repeats the short preview only; it must not silently imply that the entire remote audio file was downloaded.

## Windows Explorer and built-in client exchange

AI Studio should design the Explorer/client bridge. Prefer:
1. A registered application URI handler or a local authenticated IPC endpoint.
2. A structured payload containing a credential-free URL and opaque connection reference.
3. A returned local cache path plus metadata once the short preview is ready.

Avoid credentials in \`ftp://user:password@host/...\`, process command lines, clipboard text, Explorer arguments, logs, crash reports or Dynamic Media database rows. Use AI Studio's protected credential store and an authenticated local IPC channel for sensitive handoffs.

The native Dynamic Media app currently supports ordinary local filesystem paths only. It does not advertise FTP protocol support, enumerate remote directories, fetch FTP files or create remote audio/video cache derivatives.

## Acceptance requirements for the later AI Studio implementation

- A selected FTP item can move between Explorer and the AI Studio client without losing its remote identity.
- Remote credentials are never exposed in URIs, command-line arguments or logs.
- A preview cache is local, small, cancellable, expiry-aware and separate from the source file.
- A cache refresh preserves the remote item identity and updates the preview only when a newer cache is ready.
- Audio preview generation samples only a short segment and clearly marks it as a preview cache.
- Dynamic Media receives a local path before it attempts normal thumbnail, waveform, audio audition or QuickLook handling.

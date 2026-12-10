# UI regression fix console evidence

**Date:** 2026-12-10
**Problem:** the pre-fix console photos show the UI polish's emission as solid
quads: the band strips are white bars, the wordmark is a yellow rectangle, and
the active-pane and editor blooms are solid bars. The same screens show the
doubled active-pane stroke, the workspace `SEND` legend, the invisible server
port focus, the `1 ITEMS` count, the orphaned `PASTE.` consequence, and the
address formats that disagree. The diagnosis is D155: the console's additive
blend is ONE/ONE and discards the mask and tint alphas, while the host shim
scaled additive by source alpha.

The seven photos are the problem evidence, captured on the PCH-1000:

| State | Photo |
|---|---|
| Workspace | [2026-12-10-082821.jpg](../../logs/ui-bugs/2026-12-10-082821.jpg) |
| Sites | [2026-12-10-082935.jpg](../../logs/ui-bugs/2026-12-10-082935.jpg) |
| Server on | [2026-12-10-082938.jpg](../../logs/ui-bugs/2026-12-10-082938.jpg) |
| Actions | [2026-12-10-083723.jpg](../../logs/ui-bugs/2026-12-10-083723.jpg) |
| Editor | [2026-12-10-083903.jpg](../../logs/ui-bugs/2026-12-10-083903.jpg) |
| Server off | [2026-12-10-083912.jpg](../../logs/ui-bugs/2026-12-10-083912.jpg) |
| Confirm | [2026-12-10-083926.jpg](../../logs/ui-bugs/2026-12-10-083926.jpg) |

**After states:** PASS. The operator flashed `vitaftpshell-v01.00-b136.vpk` on
a PCH-1000 on 2026-12-10 and reports the same seven states plus the server
port-focus state show the host render's falloff at the wordmark, the band
strips, the active pane, and the editor focus; one pane stroke;
`X OPEN`/`X INSTALL` by row; `EDIT PORT` with the port focus; `1 ITEM`; the
grammatical consequence; and one `host:port` format. The after-state photos
are not attached to this sheet; the evidence is the operator report. The M88
row in [`../VERIFICATION.md`](../VERIFICATION.md) records the pass.

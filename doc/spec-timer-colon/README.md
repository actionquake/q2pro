# Spectator timer: a lone ':' with the spectator HUD off

In teamplay with a `timelimit`, a spectator gets a timer at the top middle
of the screen (`HUD_SpectatorTimerSetup`). Its digits, box and the ':'
between minutes and seconds are separate ghud items.

A spectator with `cl_spectatorhud 0` should see none of the spectator HUD:
`HUD_SpectatorUpdate` hides every item from 0 through `h_spectator_time_ss`.
But the separator, `h_spectator_time_sep`, is the next item after that in
`huditem_t` (`g_local.h`), so it was never hidden. The digits and the box
went away and the ':' stayed on screen.

The fix (`p_hud.c`) runs the hide loop through `h_spectator_time_sep`.

![The top middle, enlarged 2x: before, after, and the timer with the HUD on](compare.png)

## Full screen, top half

Before (aqtion), `cl_spectatorhud 0`:

![Before: the lone ':' at the top middle](before.jpg)

After (this branch), `cl_spectatorhud 0`:

![After: nothing at the top middle](after.jpg)

## How these were taken

A local `q2proded` on cliff2, with `teamplay 1`, `timelimit 20`, one bot
on each team and `bot_countashuman 1`. A windowed AQtion client connected
as a spectator, with `cl_spectatorhud 0`, and took screenshots with
`screenshot`. The same server and client were run once with the
aqtion game library and once with this branch's. With `cl_spectatorhud 1`
the timer draws as before.

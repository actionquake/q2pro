/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program; if not, write to the Free Software Foundation, Inc.,
51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "client.h"

/*
===================
CL_CheckPredictionError
===================
*/
void CL_CheckPredictionError(void)
{
    int         frame;
    int         delta[3];
    unsigned    cmd;
    int         len;

    if (cls.demo.playback) {
        return;
    }

    if (sv_paused->integer) {
        VectorClear(cl.prediction_error);
        return;
    }

    if (!cl_predict->integer || (cl.frame.ps.pmove.pm_flags & PMF_NO_PREDICTION))
        return;

    // calculate the last usercmd_t we sent that the server has processed
    frame = cls.netchan.incoming_acknowledged & CMD_MASK;
    cmd = cl.history[frame].cmdNumber;

    // compare what the server returned with what we had predicted it to be
    VectorSubtract(cl.frame.ps.pmove.origin, cl.predicted_origins[cmd & CMD_MASK], delta);

    // save the prediction error for interpolation
    len = abs(delta[0]) + abs(delta[1]) + abs(delta[2]);
    if (len <= 1 || len > 640) {
        // > 80 world units is a teleport or something
        VectorClear(cl.prediction_error);
        return;
    }

    SHOWMISS("prediction miss on %i: %i (%d %d %d)\n",
             cl.frame.number, len, delta[0], delta[1], delta[2]);

    // don't predict steps against server returned data
    if (cl.predicted_step_frame <= cmd)
        cl.predicted_step_frame = cmd + 1;

    VectorCopy(cl.frame.ps.pmove.origin, cl.predicted_origins[cmd & CMD_MASK]);

    // save for error interpolation
    VectorScale(delta, 0.125f, cl.prediction_error);
}

/*
====================
CL_ClipMoveToEntities
====================
*/
static void CL_ClipMoveToEntities(trace_t *tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, int contentmask)
{
    int         i;
    trace_t     trace;
    const mnode_t   *headnode;
    const centity_t *ent;
    const mmodel_t  *cmodel;

    for (i = 0; i < cl.numSolidEntities; i++) {
        ent = cl.solidEntities[i];

        if (cl.csr.extended && ent->current.number <= cl.maxclients && !(contentmask & CONTENTS_PLAYER))
            continue;

        if (ent->current.solid == PACKED_BSP) {
            // special value for bmodel
            cmodel = cl.model_clip[ent->current.modelindex];
            if (!cmodel)
                continue;
            headnode = cmodel->headnode;
        } else {
            headnode = CM_HeadnodeForBox(ent->mins, ent->maxs);
        }

        if (tr->allsolid)
            return;

        CM_TransformedBoxTrace(&trace, start, end,
                               mins, maxs, headnode, contentmask,
                               ent->current.origin, ent->current.angles,
                               cl.csr.extended);

        CM_ClipEntity(tr, &trace, (struct edict_s *)ent);
    }
}

/*
================
CL_Trace
================
*/
void CL_Trace(trace_t *tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, int contentmask)
{
    // check against world
    CM_BoxTrace(tr, start, end, mins, maxs, cl.bsp->nodes, contentmask, cl.csr.extended);
    tr->ent = (struct edict_s *)cl_entities;
    if (tr->fraction == 0)
        return;     // blocked by the world

    // check all other solid models
    CL_ClipMoveToEntities(tr, start, end, mins, maxs, contentmask);
}

static int pm_clipmask;

static trace_t q_gameabi CL_PMTrace(const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int contentmask)
{
    trace_t t;
    CL_Trace(&t, start, end, mins, maxs, (cl.csr.extended && contentmask) ? contentmask : pm_clipmask);
    return t;
}

static int CL_PointContents(const vec3_t point)
{
    const centity_t *ent;
    const mmodel_t  *cmodel;
    int i, contents;

    contents = CM_PointContents(point, cl.bsp->nodes, cl.csr.extended);

    for (i = 0; i < cl.numSolidEntities; i++) {
        ent = cl.solidEntities[i];

        if (ent->current.solid != PACKED_BSP) // special value for bmodel
            continue;

        cmodel = cl.model_clip[ent->current.modelindex];
        if (!cmodel)
            continue;

        contents |= CM_TransformedPointContents(point, cmodel->headnode, ent->current.origin,
                                                ent->current.angles, cl.csr.extended);
    }

    return contents;
}

/*
=================
CL_PredictMovement

Sets cl.predicted_origin and cl.predicted_angles
=================
*/
void CL_PredictAngles(void)
{
    cl.predicted_angles[0] = cl.viewangles[0] + SHORT2ANGLE(cl.frame.ps.pmove.delta_angles[0]);
    cl.predicted_angles[1] = cl.viewangles[1] + SHORT2ANGLE(cl.frame.ps.pmove.delta_angles[1]);
    cl.predicted_angles[2] = cl.viewangles[2] + SHORT2ANGLE(cl.frame.ps.pmove.delta_angles[2]);
}

void CL_PredictMovement(void)
{
    unsigned    ack, current, frame;
    pmove_t     pm;
    int         step, oldz;

    if (cls.state != ca_active) {
        return;
    }

    if (cls.demo.playback) {
        return;
    }

    if (sv_paused->integer) {
        return;
    }

    if (!cl_predict->integer || (cl.frame.ps.pmove.pm_flags & PMF_NO_PREDICTION)) {
        // just set angles
        CL_PredictAngles();
        return;
    }

    ack = cl.history[cls.netchan.incoming_acknowledged & CMD_MASK].cmdNumber;
    current = cl.cmdNumber;

    // if we are too far out of date, just freeze
    if (current - ack > CMD_BACKUP - 1) {
        SHOWMISS("%i: exceeded CMD_BACKUP\n", cl.frame.number);
        return;
    }

    if (!cl.cmd.msec && current == ack) {
        SHOWMISS("%i: not moved\n", cl.frame.number);
        return;
    }

    pm_clipmask = MASK_PLAYERSOLID;

    // remaster player collision rules
    if (cl.csr.extended) {
        if (cl.frame.ps.pmove.pm_type == PM_DEAD || cl.frame.ps.pmove.pm_type == PM_GIB)
            pm_clipmask = MASK_DEADSOLID;

        if (!(cl.frame.ps.pmove.pm_flags & PMF_IGNORE_PLAYER_COLLISION))
            pm_clipmask |= CONTENTS_PLAYER;
    }

    // copy current state to pmove
    memset(&pm, 0, sizeof(pm));
    pm.trace = CL_PMTrace;
    pm.pointcontents = CL_PointContents;
    pm.s = cl.frame.ps.pmove;
    pm.snapinitial = qtrue;

    // run frames
    while (++ack <= current) {
        pm.cmd = cl.cmds[ack & CMD_MASK];
        PmoveNew(&pm, &cl.pmp);
        pm.snapinitial = qfalse;

        // save for debug checking
        VectorCopy(pm.s.origin, cl.predicted_origins[ack & CMD_MASK]);
    }

    // run pending cmd
    if (cl.cmd.msec) {
        pm.cmd = cl.cmd;
        pm.cmd.forwardmove = cl.localmove[0];
        pm.cmd.sidemove = cl.localmove[1];
        pm.cmd.upmove = cl.localmove[2];
        PmoveNew(&pm, &cl.pmp);
        frame = current;

        // save for debug checking
        VectorCopy(pm.s.origin, cl.predicted_origins[(current + 1) & CMD_MASK]);
    } else {
        frame = current - 1;
    }

    if (pm.s.pm_type != PM_SPECTATOR && (pm.s.pm_flags & PMF_ON_GROUND)) {
        oldz = cl.predicted_origins[cl.predicted_step_frame & CMD_MASK][2];
        step = pm.s.origin[2] - oldz;
        if (step >= 63 && step < 160) {
            // check for stepping up before a previous step is completed
            unsigned delta = cls.realtime - cl.predicted_step_time;
            float prev_step = 0;
            if (delta < 100)
                prev_step = cl.predicted_step * (100 - delta) * 0.01f;

            cl.predicted_step = min(prev_step + step * 0.125f, 32);
            cl.predicted_step_time = cls.realtime;
            cl.predicted_step_frame = frame + 1;    // don't double step
        }
    }

    if (cl.predicted_step_frame < frame) {
        cl.predicted_step_frame = frame;
    }


	if (cl.predicted_viewheight_frame != cl.frame.number
#if USE_FPS
		&& cl.frame.number == cl.keyframe.number
#endif
		)
	{
		cl.predicted_viewheight_frame = cl.frame.number;
		cl.predicted_viewheight[1] = cl.predicted_viewheight[0];

		if (cl.view_predict)
		{
			if (pm.s.pm_flags & PMF_DUCKED)
				cl.predicted_viewheight[0] = cl.view_low;
			else
				cl.predicted_viewheight[0] = cl.view_high;
		}
		else
		{
			cl.predicted_viewheight[0] = pm.viewheight;
		}
	}


    // copy results out for rendering
    VectorScale(pm.s.origin, 0.125f, cl.predicted_origin);
    VectorScale(pm.s.velocity, 0.125f, cl.predicted_velocity);
    VectorCopy(pm.viewangles, cl.predicted_angles);
}

/*
===============================================================================

LASER DOT (AQtion)

The server moves our laser dot once per server frame and we then interpolate
it, so it trails our aim by about a frame plus ping. With cl_predict_laser we
draw it ourselves where we aim now, and hide the server's version.

Only the picture changes. The server still decides if there is a laser and
where the bullets go, and everyone else sees the server's dot.

===============================================================================
*/

#define LASER_STALE_MSEC    350     // server state older than this is no use

void CL_ParseLaserState(int value)
{
    if (cls.demo.playback)
        return;

    cl.laser.oldkick = value && cl.laser.state ? cl.laser.kick : 0;
    cl.laser.kick = LASER_KICK(value) * -0.1f;
    cl.laser.state = value;
    cl.laser.time = cls.realtime;
}

static bool laser_active(void)
{
    return cl_predict_laser->integer > 0 && !cls.demo.playback
        && cl.laser.state && cls.realtime - cl.laser.time < LASER_STALE_MSEC
        && cl.frame.ps.stats[STAT_HEALTH] > 0
        && cl.frame.ps.pmove.pm_type == PM_NORMAL;
}

// The server's version of our dot, hidden while we draw our own.
int CL_PredictLaserEntity(void)
{
    return laser_active() ? LASER_ENTITY(cl.laser.state) : 0;
}

void CL_AddPredictedLaser(void)
{
    vec3_t start, end, angles, forward, right;
    entity_t dot;
    trace_t tr;
    float height, dist;
    int i, style, mask;

    if (!laser_active())
        return;

    // same line as the bullets: eye height, our aim, weapon ride up
    if (cl_predict->integer && (cl_predict_crouch->integer == 2 || (cl_predict_crouch->integer && cl.view_predict)))
        height = cl.predicted_viewheight[1]
            - (cl.predicted_viewheight[1] - cl.predicted_viewheight[0]) * CL_KEYLERPFRAC;
    else
        height = cl.oldframe.ps.viewoffset[2]
            + cl.lerpfrac * (cl.frame.ps.viewoffset[2] - cl.oldframe.ps.viewoffset[2]);

    VectorCopy(cl.predicted_angles, angles);
    angles[PITCH] += cl.laser.oldkick + CL_KEYLERPFRAC * (cl.laser.kick - cl.laser.oldkick);
    AngleVectors(angles, forward, right, NULL);

    style = LASER_STYLE(cl.laser.state);
    if (style == 1)
        height -= 8;

    VectorCopy(cl.playerEntityOrigin, start);
    start[2] += height;
    if (style && info_hand->integer != 2)
        VectorMA(start, info_hand->integer == 1 ? -8 : 8, right, start);
    VectorMA(start, 8192, forward, end);

    mask = CONTENTS_SOLID | CONTENTS_MONSTER | CONTENTS_DEADMONSTER;
    if (cl.csr.extended)
        mask |= CONTENTS_PLAYER;
    CL_Trace(&tr, start, end, vec3_origin, vec3_origin, mask);

    if (tr.fraction == 1 || (tr.surface && (tr.surface->flags & SURF_SKY)))
        return;

    memset(&dot, 0, sizeof(dot));
    dot.model = cl.model_draw[LASER_MODEL(cl.laser.state)];
    if (!dot.model)
        return;
    VectorMA(tr.endpos, -4, forward, dot.origin);

    // V_RenderView moves the camera by this much after us
    for (i = 0; i < 3; i++)
        dot.origin[i] += 1.0f / 16;

    // The screen has an even number of pixels, so crosshairs are centered on
    // the pixel right of and below the exact middle. Go there too.
    if (cl.refdef.width > 0 && cl.refdef.height > 0) {
        dist = Distance(start, tr.endpos) - 4;
        VectorMA(dot.origin, dist * tanf(cl.refdef.fov_x * (M_PIf / 360)) / cl.refdef.width, cl.v_right, dot.origin);
        VectorMA(dot.origin, -dist * tanf(cl.refdef.fov_y * (M_PIf / 360)) / cl.refdef.height, cl.v_up, dot.origin);
    }

    VectorCopy(dot.origin, dot.oldorigin);
    dot.flags = RF_TRANSLUCENT;
    dot.alpha = 0.70f;
    V_AddEntity(&dot);
}

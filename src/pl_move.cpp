#include <cmath>
#include "bsp.h"
#include "bsp_trace.h"
#include "input.h"
#include "pl_move.h"
#include "geo.h"
#include "raymath.h"
#include "common/bounds_defs.h"

// Acceleration values
#define PM_ACCEL_GROUND 	 	20.0f
#define PM_ACCEL_AIR		 	 4.0f

// Friction values
#define PM_FRICTION_GROUND 		20.25f
#define PM_FRICTION_AIR 	  	 2.11f

// Speed values
#define PM_SPEED_GROUND			480.0f
#define PM_SPEED_AIR			500.0f

// Stair step height:
// if player is grounded and movement obstructed by wall, 
// trace will be moved up by (PM_STEP_Z) units on z axis. 
#define PM_STEP_Z 				16.0f

#define PM_GRAVITY 				2500.0f
#define PM_BASE_JUMP_FORCE		 600.0f

// Remove a vector's z component
Vector3 pm_ClipZ(Vector3 vec) { return Vector3Normalize((Vector3) { vec.x, vec.y, 0 }); }

// Get desired direction of player movemeent
Vector3 pm_GetWishDir(Comp_Transform *ct, InputHandler *input) {
	// Get look direction
	Vector3 look = ct->forward; 
	Vector3 forward = pm_ClipZ(look);
	Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, WORLD_UP));

	// Read keyboard input
	int input_f[2] = {
		(input_GetActionState(ACT_MOV_FWD) 	== INPUT_DOWN ? 1 : 0),
		(input_GetActionState(ACT_MOV_BACK)  == INPUT_DOWN ? 1 : 0)
	};

	int input_s[2] = {
		(input_GetActionState(ACT_MOV_RIGHT) == INPUT_DOWN ? 1 : 0),
		(input_GetActionState(ACT_MOV_LEFT)  == INPUT_DOWN ? 1 : 0)
	};

	Vector3 wish_f = Vector3Scale(forward, input_f[0] - input_f[1]);
	Vector3 wish_s = Vector3Scale(right, input_s[0] - input_s[1]); 

	Vector3 sum = pm_ClipZ(Vector3Add(wish_f, wish_s));
	return Vector3Normalize(sum);
}

// Manage acceleration
void pm_Accelerate(Comp_Transform *ct, Vector3 wish_dir, float wish_speed, float accel, float dt) {
	float cur_speed = Vector3DotProduct(ct->velocity, wish_dir);
	float add_speed = wish_speed - cur_speed;
	if(add_speed <= 0) return;

	float accel_speed = accel * dt * wish_speed;
	if(accel_speed > add_speed) accel_speed = add_speed;

	ct->velocity = Vector3Add(ct->velocity, Vector3Scale(wish_dir, accel_speed));
}

// Return empyt movement trace data struct
Pm_TraceData Pm_TraceDataEmpty() {
	Pm_TraceData pm = (Pm_TraceData) {0};
	
	pm.start_in_solid = -1;
	pm.end_in_solid = -1;

	return pm;
}

// Trace player movement through world
void pm_TraceMove(Bsp_Data *bsp, Comp_Transform *ct, Vector3 start, Vector3 wish_vel, Pm_TraceData *pm, float dt) {
	*pm = Pm_TraceDataEmpty();
	pm->origin = start;
	pm->start_vel = wish_vel;
	Vector3 clip_base = wish_vel;

	Vector3 dest = start, vel = wish_vel;
	float t_remain = 1.0f;

	Vector3 clips[PM_MAX_CLIPS] = {0};
	u8 num_clips = 0;

	for(u8 i = 0; i < PM_MAX_BUMPS; i++) {
		// End slide trace if velocity is too small
		if(Vector3LengthSqr(vel) <= PM_STOP_EPS) break;	

		Vector3 move = Vector3Scale(vel, t_remain*dt); 	

		Clip_Trace tr = Clip_TraceEmpty();
		clip_TraceWorld(bsp, &tr, dest, Vector3Add(dest, move), BoxExtents(ct->bounds), ct->trace_offset);

		// Move destination forward
		dest = Vector3Add(dest, Vector3Scale(move, tr.best_t));

		// No obstruction, do full movement without clipping
		if(tr.best_t >= 1.0f) break;
		t_remain *= (1 - tr.best_t);

		if(tr.best_t > 0.0f) {
			clip_base = vel;
			num_clips = 0;
		}

		if(num_clips >= PM_MAX_CLIPS) break;
		clips[num_clips++] = tr.normal;
		
		// Clip against planes
		/*
		for(u8 j = 0; j < num_clips; j++) {
			float into = Vector3DotProduct(vel, clips[j]);
			if(into >= 0.0f) continue; 

			pm_ClipVelocity(vel, clips[j], &vel, 1.01f);
		}
		*/

		bool found = false;
		for(u8 j = 0; j < num_clips && !found; j++) {
			Vector3 test;
			pm_ClipVelocity(clip_base, clips[j], &test, 1.001f);

			found = true;
			for(u8 k = 0; k < num_clips; k++) {
				if(k != j && Vector3DotProduct(test, clips[k]) < 0.0f) { 
					found = false;
					break;
				}
			}

			if(found) vel = test;
		}

		if(!found) {
			if(num_clips != 2) {
				vel = Vector3Zero();
				break;
			}

			Vector3 dir = Vector3Normalize(Vector3CrossProduct(clips[0], clips[1]));
			vel = Vector3Scale(dir, Vector3DotProduct(dir, vel));
		}

		if(Vector3DotProduct(vel, wish_vel) < 0.0f) {
			vel = Vector3Zero();
			break;
		}
	}
	
	pm->move_dist = Vector3Distance(start, dest);
	pm->fraction = pm->move_dist / Vector3Length(wish_vel);

	pm->end_vel = vel; 
	pm->end_pos = dest;
}

// Check if grounded
bool pm_CheckGround(Comp_Transform *ct, Bsp_Data *bsp, Vector3 position) {
	Clip_Trace tr = Clip_TraceEmpty();
	clip_TraceWorld(bsp, &tr, ct->position, Vector3Add(ct->position, Vector3Scale(WORLD_DOWN, 1.0f)), BoxExtents(ct->bounds), ct->trace_offset);

	/*
	Vector3 feet = ct->position;
	feet.z = ct->bounds.min.z;
	clip_TraceWorld(bsp, &tr, feet, Vector3Add(feet, Vector3Scale(WORLD_DOWN, 1.0f)), Vector3Zero());
	*/

	/*
	if(tr.best_t < 1.0f && tr.normal.z >= PM_FLOOR_NORM_Z) {
		ct->ground_normal = tr.normal;
		return true;
	}

	ct->ground_normal = Vector3Zero();
	return false;
	*/

	if(tr.best_t < 1.0f) {
		ct->ground_normal = tr.normal;
		if(tr.normal.z >= PM_FLOOR_NORM_Z)
			return true;
	} else {
		ct->ground_normal = Vector3Zero();
	}

	return false;
}

// Player movement when grounded.  Handles stepping
void pm_GroundMove(Comp_Transform *ct, Pm_TraceData *pm, Vector3 start, Vector3 wish_vel, Bsp_Data *bsp, float dt) {
	// First, do a air/base trace to use if no stepping is possible
	Pm_TraceData base_pm = Pm_TraceDataEmpty();	
	pm_TraceMove(bsp, ct, start, wish_vel, &base_pm, dt);

	*pm = base_pm;
	if(Vector3LengthSqr(base_pm.start_vel) <= PM_STOP_EPS) return;
	if(base_pm.fraction >= 1.0f) return;

	Vector3 step_start = start; 
	step_start.z += PM_STEP_Z;

	// Do step trace:
	// checks if moving up by step height allows moving forward further than base
	Pm_TraceData step_pm = Pm_TraceDataEmpty();
	pm_TraceMove(bsp, ct, step_start, (Vector3) { wish_vel.x, wish_vel.y, 0.0f }, &step_pm, dt);

	float dist_base = Vector2Distance( (Vector2) { base_pm.origin.x, base_pm.origin.y }, (Vector2) { base_pm.end_pos.x, base_pm.end_pos.y } );
	float dist_step = Vector2Distance( (Vector2) { base_pm.origin.x, base_pm.origin.y }, (Vector2) { step_pm.end_pos.x, step_pm.end_pos.y } );
	
	Clip_Trace tr = Clip_TraceEmpty();
	Vector3 p0 = step_pm.end_pos, p1 = Vector3Add(p0, Vector3Scale(WORLD_DOWN, PM_STEP_Z));
	clip_TraceWorld(bsp, &tr, p0, p1, BoxExtents(ct->bounds), ct->trace_offset);
	
	bool use_step = (dist_step > dist_base);

	// Stepping onto sloped surfaces can cause no-clipping issues,
	// so don't allow it...
	if(tr.normal.z < 1.0f)
		use_step = false;

	if(tr.start_solid && tr.end_solid)
		use_step = false;

	if(!use_step) {
		*pm = base_pm;
		return;
	}

	Vector3 down_vel = Vector3Scale(WORLD_DOWN, PM_STEP_Z);

	// Step down:
	// after doing a step up, push player down to the ground instead of x units up
	Pm_TraceData down_pm = Pm_TraceDataEmpty();
	down_pm.origin = step_pm.end_pos;
	pm_TraceMove(bsp, ct, down_pm.origin, down_vel, &down_pm, 1);

	float down_dist = Vector2Distance( (Vector2) { base_pm.origin.x, base_pm.origin.y }, (Vector2) { down_pm.end_pos.x, down_pm.end_pos.y } );

	tr = Clip_TraceEmpty();
	p0 = step_pm.end_pos;
	p1 = Vector3Add(p0, Vector3Scale(WORLD_DOWN, PM_STEP_Z));
	clip_TraceWorld(bsp, &tr, p0, p1, BoxExtents(ct->bounds), ct->trace_offset);

	bool use_down = false;
	if(down_pm.fraction < 1.0f && (down_dist > dist_base + 0.001f) && (down_pm.end_pos.z > base_pm.end_pos.z + 0.1f)) use_down = true;
	if(tr.start_solid && tr.end_solid) use_down = false;
	if(tr.normal.z < 1.0f) use_down = false;

	if(use_down) { 
		step_pm.end_pos.z = down_pm.end_pos.z;
	} else {
		*pm = base_pm;
		return;
	}

	*pm = step_pm;
}

void pm_ApplyGravity(Comp_Transform *ct, float dt) {
	// Don't add falling force if grounded
	/*
	if(ct->on_ground) { 
		return;
	}
	*/

	if(ct->ground_normal.z >= PM_FLOOR_NORM_Z) {
		return;
	}

	//float slope = (1.0f - (fabsf(ct->ground_normal.z - fabsf(ct->ground_normal.x + ct->ground_normal.y))));
	//if(ct->ground_normal.z == 0.0f) slope = 1.0f;

	ct->velocity.z -= (PM_GRAVITY) * dt;
}

void pm_Friction(Comp_Transform *ct, Bsp_Data *bsp, float dt) {
	float val = (ct->on_ground) ? PM_FRICTION_GROUND : PM_FRICTION_AIR;

	Vector3 vel = ct->velocity;
	vel.z = 0;

	float speed = Vector3Length(vel);

	if(speed < 1.0f) {
		ct->velocity.x = 0;
		ct->velocity.y = 0;

		return;
	}

	if(ct->on_ground) {
		Vector3 start  = Vector3Add(ct->position, Vector3Scale(ct->velocity, 1.0f / 16.0f));
		Vector3 dest = start; 
		dest.z -= (PM_STEP_Z*4);

		Clip_Trace tr = Clip_TraceEmpty();
		clip_TraceWorld(bsp, &tr, start, dest, Vector3Zero(), ct->trace_offset);

		if(tr.best_t == 1.0f) {
			val *= 1.25f;
		}
	}

	float remove = speed * val * dt;
	float new_speed = fmaxf(speed - remove, 0);
	vel = Vector3Scale(vel, new_speed / speed);

	ct->velocity.x = vel.x;
	ct->velocity.y = vel.y;
}

void pm_ClipVelocity(Vector3 in, Vector3 normal, Vector3 *out, float bounce) {
	float backoff = Vector3DotProduct(in, normal) * bounce;

	Vector3 change = Vector3Scale(normal, backoff);
	*out = Vector3Subtract(in, change);

	if(fabsf(out->x) < PM_STOP_EPS) out->x = 0;
	if(fabsf(out->y) < PM_STOP_EPS) out->y = 0;
	if(fabsf(out->z) < PM_STOP_EPS) out->z = 0;
}

void pm_Jump(Comp_Transform *ct, InputHandler *input) {
	if(!ct->on_ground) return;
	if(!input_GetActionState(ACT_JUMP)) return;

	pm_ClipVelocity(ct->velocity, WORLD_UP, &ct->velocity, 1.0f);
	ct->velocity.z += PM_BASE_JUMP_FORCE;
}

void pm_Move(Comp_Transform *ct, Bsp_Data *bsp, Ent_Handler *handler, float dt) {
	InputHandler *input = input_GetPointer();

	Vector3 wish_dir = pm_GetWishDir(ct, input);

	// Check if grounded
	ct->on_ground = pm_CheckGround(ct, bsp, ct->position);

	pm_UpdateCrouch(ct, bsp, handler, input);

	// Calculate wish velocity
	float wish_speed = (ct->on_ground) ? PM_SPEED_GROUND : PM_SPEED_AIR;
	Vector3 wish_vel = Vector3Scale(wish_dir, wish_speed);

	// Apply friction
	pm_Friction(ct, bsp, dt);

	// Accelerate
	float accel = (ct->on_ground) ? PM_ACCEL_GROUND : PM_ACCEL_AIR;
	if(ct->flags & CT_CROUCH) accel *= 0.25f;
	pm_Accelerate(ct, wish_dir, wish_speed, accel, dt);

	// Stop player from falling through ground
	pm_ClipVelocity(ct->velocity, ct->ground_normal, &ct->velocity, 1.0001f);

	// Check for jump
	pm_Jump(ct, input);

	// Fall down
	pm_ApplyGravity(ct, dt);

	ct->on_ground = pm_CheckGround(ct, bsp, ct->position);

	// Trace movement
	Pm_TraceData pm = Pm_TraceDataEmpty();
	if(ct->on_ground)
		pm_GroundMove(ct, &pm, ct->position, ct->velocity, bsp, dt);
	else
		pm_TraceMove(bsp, ct, ct->position, ct->velocity, &pm, dt);

	// Update transform values 
	ct->velocity = pm.end_vel;
	ct->position = pm.end_pos;

	ct->bounds = BoxRecenter(ct->bounds, ct->position);
}

bool pm_CheckCrouchCancel(Comp_Transform *ct, Bsp_Data *bsp, Ent_Handler *handler, Vector3 pos) {
	Clip_Trace tr = Clip_TraceEmpty();
	clip_TraceWorld(bsp, &tr, pos, Vector3Add(pos, WORLD_UP), BODY_MEDIUM, Vector3Zero());

	if(tr.start_solid || tr.best_t < 1.0f)
		return false;

	return true;
}

void pm_UpdateCrouch(Comp_Transform *ct, Bsp_Data *bsp, Ent_Handler *handler, InputHandler *input) {
	float half_diff = (BODY_MEDIUM.z - BODY_MEDIUM_CROUCH.z) * 0.5f;
	bool crouch_requested = (input_GetActionState(ACT_CROUCH) == INPUT_DOWN);

	// Crouch is ON
	if(ct->flags & CT_CROUCH) {
		// Important! Bring trace offset DOWN.
		// If offset is zero while bounding box is half height, world traces will be incorrect an noclips happen  
		ct->trace_offset.z = -half_diff;
		ct->bounds = ExtentsToBoxAt(BODY_MEDIUM_CROUCH, ct->position);

		// Check if stand possible when crouch key is up
		if(!crouch_requested) {
			if(pm_CheckCrouchCancel(ct, bsp, handler, ct->position)) {
				// Reset comp_transform state for standing
				ct->flags &= ~CT_CROUCH;								// unset flag
				ct->trace_offset = Vector3Zero();						// zero out offset
				ct->bounds = ExtentsToBoxAt(BODY_MEDIUM, ct->position);	// change to default aabb	
				return;
			}
		}

	// Crouch is OFF
	} else {
		// Toggle ON when key is down
		if(crouch_requested) {
			// Set crouch flag
			ct->flags |= CT_CROUCH;
			
			// Push down to floor otherwise, player might fall through
			Vector3 feet = (Vector3) { ct->position.x, ct->position.y, ct->position.z + half_diff };
			Vector3 ext = (Vector3) { BODY_MEDIUM.x, BODY_MEDIUM.y, 0.0f };

			Clip_Trace tr = Clip_TraceEmpty();
			clip_TraceWorld(bsp, &tr, ct->position, feet, ext, ct->trace_offset);

			if( (tr.start_solid || tr.best_t < 1.0f) && tr.point.z < ct->position.z ) {
				ct->position.z = tr.point.z + BODY_MEDIUM.z;
			}
		}
	}
}


#include "raylib.h"
#include "raymath.h"
#include "input.h"
#include "geo.h"
#include "player.h"
#include "pl_move.h"
#include "common/bounds_defs.h"
#include "game.h"

void player_Init(Entity *ent, SpawnPoint *spawn_point) {
	Comp_Transform *ct = &ent->ct;

	//ct->position.z += 24.0f;
	ct->bounds = ExtentsToBoxAt(BODY_MEDIUM, ct->position);

	ct->velocity = Vector3Zero();
}

void player_Tick(Entity *ent, Ent_Handler *handler, Bsp_Data *bsp, float dt) {
	Comp_Transform *ct = &ent->ct;
	pm_Move(ct, bsp, handler, dt);
}

void player_Render(Entity *ent, float alpha) {
}

void player_Update(Entity *ent, float dt) {
	player_MouseLook(ent, dt);

	if(input_GetActionState(ACT_JUMP) == INPUT_PRESSED) {
		//ent->ct.flags |= CT_JUMP_REQ;
		ent->ct.jump_timer = 10;
	}
}

void player_MouseLook(Entity *ent, float dt) {
	Vector2 md = input_MouseDelta();	
	Comp_Transform *ct = &ent->ct;
		
	ct->yaw -= md.x;
	ct->pitch = Clamp(ct->pitch - md.y, -PM_PITCH_MAX, PM_PITCH_MAX);

	Vector3 look = Vector3Normalize( (Vector3) {
		.x = cosf(ct->yaw) * cosf(ct->pitch),
		.y = sinf(ct->yaw) * cosf(ct->pitch),
		.z = sinf(ct->pitch)
	} );

	ct->forward = look;
	ct->qrot = QuaternionFromEuler(ct->pitch, ct->yaw, ct->roll);
}

void player_PerFrameUpdate(Ent_Handler *handler, float dt) {
	i32 id = handler->cl_player_id;	
	if(id <= -1) return;

	player_MouseLook(&handler->ents[id], dt);
}


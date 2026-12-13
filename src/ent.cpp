#include <complex>
#include <cstdio>
#include <cstring>
#include "bsp.h"
#include "geo.h"
#include "message.h"
#include "player.h"
#include "raylib.h"
#include "raymath.h"
#include "ent.h"
#include "r_map.h"

Ent_Handler *_ent_handler_self_ptr;
Ent_Handler *ent_handler_GetInstance() { return _ent_handler_self_ptr; }

float _a = 0;

SpawnPoint spawn_point_Make(Bsp_Data *bsp, Bsp_Entity *bsp_ent) {
	SpawnPoint spawn_point = (SpawnPoint) {0};
	
	for(i32 i = 0; i < bsp_ent->num_props; i++) {
		Bsp_EntProperty *prop = &bsp_ent->props[i];

		if(memcmp(prop->key, "ent_type", strlen("ent_type")) == 0) 
			sscanf(prop->val, "%d", &spawn_point.ent_type);

		if(memcmp(prop->key, "model", strlen("model")) == 0) {
			char *val = prop->val + 1;	// Skip the '*' character 
			sscanf(val, "%d", &spawn_point.bsp_model);
		}
		
		if(memcmp(prop->key, "classname", strlen("classname")) == 0) 
			memcpy(spawn_point.classname, prop->val, strlen(prop->val));	

		if(memcmp(prop->key, "extra", strlen("extra")) == 0)
			memcpy(spawn_point.extra, prop->val, strlen(prop->val));

		if(memcmp(prop->key, "angle", strlen("angle")) == 0)
			sscanf(prop->val, "%d", &spawn_point.angle);

		if(memcmp(prop->key, "origin", strlen("origin")) == 0) {
			i32 v[3];
			sscanf(prop->val, "%d %d %d", &v[0], &v[1], &v[2]);
			spawn_point.origin = (Vector3) { (f32)v[0], (f32)v[1], (f32)v[2] };
		}
	}

	return spawn_point;
}

void ent_handler_Init(Ent_Handler *handler, Bsp_Data *bsp) {
	_ent_handler_self_ptr = handler;

	Vector3 player_start = Vector3Zero();

	std::vector<SpawnPoint> spawn_points;
	spawn_points.reserve(bsp->num_entities);

	handler->num_ents = bsp->num_entities;
	handler->ents = (Entity*)malloc(sizeof(Entity) * handler->num_ents);

	for(i32 i = 0; i < bsp->num_entities; i++)
		spawn_points.push_back(spawn_point_Make(bsp, &bsp->entities[i]));

	for(i32 i = 0; i < spawn_points.size(); i++) {
		SpawnPoint *spawn = &spawn_points[i];
		Entity *ent = &handler->ents[i];
		*ent = (Entity) {0};

		ent->data.ent_type = spawn->ent_type;
		ent->ct.position = spawn->origin;
		ent->ct_prev = ent->ct;

		if(spawn->bsp_model) {
			ent->data.bsp_model = spawn->bsp_model;
			bsp->brush_lists[ent->data.bsp_model].ent = i;

			ent->gfx.model = r_BspModelToRenderModel(bsp, lm_GetInstance(), spawn->bsp_model);
			msg_Print("MADE BSP GFX MODEL", ANSI_YELLOW);

			Vector3 origin = BoxCenter(GetModelBoundingBox(ent->gfx.model));

			ent->ct.position = origin; 
			ent->ct_prev = ent->ct;

			//ent->gfx.model.transform = MatrixMultiply(MatrixTranslate(origin.x, origin.y, origin.z), ent->gfx.model.transform);
		}

		if(spawn->ent_type == ENT_PLAYER) {
			handler->cl_player_id = i;
			ent->data.ent_type = ENT_PLAYER;

			player_Init(ent, spawn);
		}

		if(spawn->ent_type == ENT_TRIGGER_ZONE) {
			ent->data.ent_type = ENT_TRIGGER_ZONE;
			ent->ct.flags |= CT_NOCLIP;
		}
	}
}

void ent_handler_Close(Ent_Handler *handler) {
	if(handler->ents) free(handler->ents);
	*handler = (Ent_Handler) {0};
}

void ent_handler_Tick(Ent_Handler *handler, Bsp_Data *bsp, float tick_dt) {
	for(u16 i = 0; i < handler->num_ents; i++) {
		Entity *ent = &handler->ents[i];
		if(!ent->data.ent_type) continue;

		if(ent->data.ent_type == ENT_PLAYER) player_Tick(ent, handler, bsp, tick_dt);
	}
}

void ent_Handler_Render(Ent_Handler *handler, float alpha) {
	for(u16 i = 0; i < handler->num_ents; i++) {
		Entity *ent = &handler->ents[i];
		if(!ent->data.ent_type) continue;

		if(ent->data.ent_type == ENT_PLAYER) {
			player_Render(ent, alpha);
		} 
		
		if(ent->data.bsp_model) {
			if(ent->data.ent_type == 4) {
				_a += 90.0f * GetFrameTime();
				//ent->gfx.model.transform = MatrixRotateX(_a*DEG2RAD); 
				//ent->gfx.model.transform = MatrixRotate((Vector3 {0, 1, 0}), _a*DEG2RAD);
				/*
				ent->gfx.model.transform = MatrixMultiply(
						MatrixRotateX(_a * DEG2RAD),
						MatrixTranslate(ent->ct.position.x, ent->ct.position.y, ent->ct.position.z) 
						);
				*/

				//DrawModelEx(ent->gfx.model, Vector3Zero(), (Vector3) { 1, 0, 0 }, _a, Vector3One(), WHITE);

				//Matrix r = MatrixRotateX(_a*DEG2RAD);
				/*
				Matrix r = MatrixRotateXYZ( (Vector3) {_a * DEG2RAD, 0, 0 } );
				Matrix t = MatrixTranslate(ent->ct.position.x, ent->ct.position.y, ent->ct.position.z);
				Matrix _matrix = MatrixMultiply(r, t);
				ent->gfx.model.transform = _matrix;
				*/

				Vector3 origin = ent->ct.position;
				Matrix to_origin = MatrixTranslate(-origin.x, -origin.y, -origin.z);

				float angle = _a * DEG2RAD;
				Matrix rot = MatrixRotateX(angle);				

				Matrix to_world = MatrixTranslate(origin.x, origin.y, origin.z);

				Matrix matrix_final = MatrixMultiply(to_origin, rot);
				matrix_final = MatrixMultiply(matrix_final, to_world);

				ent->gfx.model.transform = matrix_final;
			} 

			DrawModel(ent->gfx.model, Vector3Zero(), 1.0f, WHITE);


			//DrawModelEx(ent->gfx.model, Vector3Zero(), (Vector3) { 0, 1, 0 }, _a, Vector3One(), WHITE);
		}
	}
}

void ent_Handler_Update(Ent_Handler *handler, float dt) {
	for(u16 i = 0; i < handler->num_ents; i++) {
		Entity *ent = &handler->ents[i];
		if(!ent->data.ent_type) continue;

		if(ent->data.ent_type == ENT_PLAYER) player_Update(ent, dt);
	}
}


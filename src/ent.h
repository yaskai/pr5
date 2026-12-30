#pragma once

#include "common/nums.h"
#include "bsp.h"
#include "raylib.h"
#include <istream>
#include <vector>

enum ENTITY_TYPE : u16 {
	ENT_WORLD			= 0, 
	ENT_PLAYER			= 1,
	ENT_TRIGGER_ZONE	= 2,
	ENT_PLATFORM		= 3,
	ENT_DOOR			= 4,
};

// --
#define ENT_ACTIVE		0x01
// --
#define ENT_TRIGGERED	0x02
// --
#define ENT_OPEN		0x04
// --

// Base data component
typedef struct {
	char targetname[32];	// What this entity is called 
	char target[32];		// Name of other entity to trigger 

	int bsp_model;

	float delay;

	u16 id;
	u16 ent_type;			// Type of this entity (player, ammo pickup, enemy, etc.)

	u8 flags;

} Comp_Data;

// Flag for transorm component to use if character is crouching
#define CT_NOCLIP		0x01
#define CT_CROUCH_REQ 	0x02
#define CT_CROUCH	 	0x04
#define CT_JUMP_REQ		0x08
// Transform component
typedef struct {
	BoundingBox bounds;

	Quaternion qrot;
	
	Vector3 position;
	Vector3 velocity;
	Vector3 forward;
	Vector3 ground_normal;
	Vector3 wish_dir;
	Vector3 trace_offset;
	Vector3 origin;

	float pitch, yaw, roll;

	// Extra variables for rotation control:
	// used to rotate thing's in place on their forward axis (eg. fan brush entities)
	float rot_angle;
	float rot_speed;

	u16 parent;

	// Number of frames to wait until grounded to jump 
	i8 jump_timer;

	bool on_ground;

	// Extra state flags
	u8 flags;
	
} Comp_Transform;

// Health component
typedef struct {
	BoundingBox hitbox;	

	float dmg_cooldown;	// Damage cooldown timer

	i8 amount;			// HP count

	i8 on_hit;			// Index of hit() function pointer in hit functions table
	i8 on_die;			// Index of die() function pointer in die functions table

	u8 flags;

} Comp_Health;

typedef struct {
	Model model;
	
} Comp_GfxData;

typedef struct {
	Comp_Data data;
	Comp_Transform ct, ct_prev;
	Comp_Health health;
	Comp_GfxData gfx;

} Entity;

typedef struct {
	char classname[32];

	char targetname[32];
	char target[32];

	Vector3 origin;

	int angle;
	int bsp_model;
	int ent_type;

	float pitch, yaw, roll;

	u16 id;
	
} SpawnPoint;

SpawnPoint spawn_point_Make(Bsp_Data *bsp, Bsp_Entity *bsp_ent);

enum UseType : u8 {
	UT_TOGGLE 	= 0,
	UT_ON		= 1,
	UT_OFF		= 2,
}; 

typedef struct {
	float time;

	char target[32];
	u16 caller_id;

	u8 use_type;

} Event;

typedef struct {
	Entity *ents;		// Entity array
	u16 num_ents;		// Entity count
	u16 cl_player_id;	// Index of player entity controlled by client 

} Ent_Handler;

Ent_Handler *ent_handler_GetInstance();

void ent_handler_Init(Ent_Handler *handler, Bsp_Data *bsp);
void ent_handler_Close(Ent_Handler *handler);

void ent_handler_Tick(Ent_Handler *handler, Bsp_Data *bsp, float tick_dt);
void ent_Handler_Render(Ent_Handler *handler, float alpha);
void ent_Handler_Update(Ent_Handler *handler, float dt);


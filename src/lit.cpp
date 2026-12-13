#include <algorithm>
#include <cstdlib>
#include <stdlib.h>
#include <cstring>
#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "lit.h"
#include "bsp.h"
#include "message.h"

#define LM_PAD 2

static float style_values[256];
static int last_tick = -1;

static const char *style_patterns[] = {
	"m",												//  0: steady
	"mmmmamammmmmammamm",								//  1: flicker
	"abcdefghijklmlkjihgfedcb",							//  2: slow pulse
	"mmmmmaaaaammmmmaaaaaabcdefgabcdefg",				//  3: candle 1
	"mamamamamama",										//  4: fast strobe
	"jklmnopqrstuvwxyzyxwvutsrqponmlkj",				//  5: gentle pulse 1, no fade to black
	"nmonqnmomnmomomno",								//  6: flicker 2					
	"mmmaaaabcdefgmmmmaaaammmaamm",						//  7: candle 2
	"mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa",		//  8: candle 3
	"aaaaaaaazzzzzzzz",									//  9: slow strobe 4
	"mmamammmmammamamaaamammma",						// 10: fluorescent flicker
	"abcdefghijklmnopqrrqponmlkjihgfedcba",				// 11: slow pulse, fade to black
};
static const int NUM_PATTERNS = sizeof(style_patterns) / sizeof(style_patterns[0]);

static void lm_UpdateFace(Lightmap *lm, Bsp_Data *bsp, u32 face_id) {
	Lm_DecoupledEntry *entry = &bsp->bspx_lm.entries[face_id];
	if(entry->w == 0 || entry->h == 0) return;
	if(bsp->faces[face_id].styles[0] == 255) return;

	Bsp_Face *face = &bsp->faces[face_id];
	i32 w = entry->w, h = entry->h;
	i32 bw = w + LM_PAD * 2, bh = h + LM_PAD * 2;

	std::vector<u8> block(bw * bh * 4);

	for(i32 y = 0; y < bh; y++) {
		for(i32 x = 0; x < bw; x++) {
			i32 luxel = std::clamp(y - LM_PAD, 0, h - 1) * w + std::clamp(x - LM_PAD, 0, w - 1);
			float sum[3] = {0};

			for(int k = 0; k < 4 && face->styles[k] != 255; k++) {
				u8 *src = bsp->bspx_lm.rgb + (entry->lm_offset + k * w * h + luxel) * 3;
				for(int c = 0; c < 3; c++) sum[c] += src[c] * style_values[face->styles[k]];
			}

			u8 *dst = &block[(y * bw + x) * 4];
			for(int c = 0; c < 3; c++) dst[c] = (u8)fminf(sum[c], 255.0f); 
			dst[3] = 255;
		}
	}

	Rectangle rec = { lm->uvs[face_id].x - LM_PAD, lm->uvs[face_id].y - LM_PAD, (float)bw, (float)bh };
	UpdateTextureRec(lm->tex, rec, block.data());
}

void lm_Update(Lightmap *lm, Bsp_Data *bsp, double time) {
	int tick = (int)(time * 10);
	if(tick == last_tick) return;

	bool changed[256] = {0};
	for(int s = 0; s < NUM_PATTERNS; s++) {
		const char *p = style_patterns[s];
		float val = (p[tick % strlen(p)] - 'a') / 12.0f;
		
		changed[s] = (val != style_values[s]);
		style_values[s] = val;
	}

	for(u32 i = 0; i < lm->num_uvs; i++) {
		u8 *styles = bsp->faces[i].styles;

		for(u8 k = 0; k < 4; k++) {
			if(!changed[styles[k]]) continue;
			lm_UpdateFace(lm, bsp, i);
			break;
		}
	}
}

Lightmap lm_Construct(Bsp_Data *bsp) {
	msg_Print("lm_Construct()", ANSI_BLUE);

	Lightmap lm = (Lightmap) {0};

	lm.num_uvs = bsp->num_faces;
	lm.uvs = (Rectangle*)calloc(lm.num_uvs, sizeof(Rectangle));
	
	i32 atlas_w = 1024;
	i32 cX = 4, cY = 0;
	i32 row_h = 4;

	for(u32 i = 0; i < lm.num_uvs; i++) {
		Lm_DecoupledEntry *entry = &bsp->bspx_lm.entries[i];
		if(entry->w == 0 || entry->h == 0) continue;

		i32 pw = entry->w + LM_PAD * 2;
		i32 ph = entry->h + LM_PAD * 2;

		if(cX + pw > atlas_w) {
			cX = 0;
			cY += row_h;
			row_h = 0;
		}

		lm.uvs[i] = (Rectangle) { .x = (float)(cX+LM_PAD), .y = (float)(cY+LM_PAD), .width = (float)entry->w, .height = (float)entry->h };
		cX += pw;

		if(ph > row_h) row_h = ph;
	}

	i32 atlas_h = cY + row_h;
	i32 total_px = atlas_w * atlas_h * 4;
	u8 *px = (u8*)calloc(total_px, sizeof(u8));

	for(int y = 0; y < 4; y++) {
		for(int x = 0; x < 4; x++) {
			u8 *p = &px[(y * atlas_w + x) * 4];
			p[0] = p[1] = p[2] = 0; p[3] = 255;
		}
	}
	
	for(u32 i = 0; i < lm.num_uvs; i++) {
		Lm_DecoupledEntry *entry = &bsp->bspx_lm.entries[i];
		if(entry->w == 0 || entry->h == 0) continue;

		i32 w = entry->w;
		i32 h = entry->h;
		i32 ax = lm.uvs[i].x;
		i32 ay = lm.uvs[i].y;	

		u8 *src_px = bsp->bspx_lm.rgb + entry->lm_offset * 3;

		for(i32 y = -LM_PAD; y < h + LM_PAD; y++) {
			for(i32 x = -LM_PAD; x < w + LM_PAD; x++) {
				i32 sx = std::clamp(x, 0, w - 1);
				i32 sy = std::clamp(y, 0, h - 1);

				i32 src_id = (sy * w + sx) * 3;
				i32 dst_id = ((ay + y) * atlas_w + (ax + x)) * 4;

				px[dst_id+0] = src_px[src_id+0]; 
				px[dst_id+1] = src_px[src_id+1]; 
				px[dst_id+2] = src_px[src_id+2]; 
				px[dst_id+3] = 255; 
			}
		}
	}

	Image img = (Image) {
		.data = px,
		.width = atlas_w,
		.height = atlas_h,
		.mipmaps = 1,
		.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
	};

	lm.tex = LoadTextureFromImage(img);
	SetTextureFilter(lm.tex, TEXTURE_FILTER_TRILINEAR);
	SetTextureWrap(lm.tex, TEXTURE_WRAP_CLAMP);
	UnloadImage(img);

	for(int i = 0; i < 256; i++) 
		style_values[i] = 1.0f;

	last_tick = -1;

	for(u32 i = 0; i < lm.num_uvs; i++)
		lm_UpdateFace(&lm, bsp, i);

	return lm;
}


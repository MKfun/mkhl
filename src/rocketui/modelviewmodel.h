// Standalone GoldSrc MDL renderer used by the <modelview> RML element.
//
// The code is a port of the rendering part of the Half-Life 1 model viewer
// (mdlviewer) so that it can be drawn directly into the RmlUi OpenGL pass.
// It deliberately does not depend on the client module or on IEngineStudio.

#ifndef MKHL_MODELVIEWMODEL_H
#define MKHL_MODELVIEWMODEL_H

#include <vector>

#include "tier0/platform.h" // defines int32/byte, required by studio.h
#include "mathlib/mathlib.h"
#include "studio.h"

namespace rocketui
{
namespace modelview
{

using vec3_t = float[3];
using vec4_t = float[4];

class StudioModel
{
public:
	StudioModel();
	~StudioModel();

	// Loads the .mdl, its optional T.mdl texture file and demand-loaded
	// sequence groups. Textures are uploaded lazily by EnsureTextures().
	bool Load(const char *modelName);
	void Unload();
	bool IsLoaded() const { return m_pstudiohdr != nullptr; }

	void AdvanceFrame(float dt);
	int SetSequence(int sequence);
	// Selects a sequence by its label (e.g. "idle01"). Falls back to the
	// sequence index when the attribute is numeric. Returns -1 if not found.
	int SetSequenceByName(const char *name);
	int GetSequence() const { return m_sequence; }

	// Bone controllers and blending. For a static preview these should be
	// initialised to their neutral values, otherwise controllers with a
	// non-zero range (e.g. the torso yaw of player models) apply their start
	// angle and visibly twist the model.
	void SetController(int iController, float value);
	void SetMouth(float value);
	void SetBlending(int iBlender, float value);

	// GL calls, must be called while a GL context is current.
	void EnsureTextures();
	void FlushPendingTextureDeletes();
	void SetRemapColors(int topColor, int bottomColor);

	// Draws the model with the current frame and sequence. The caller is
	// responsible for the projection/model-view matrices.
	void DrawModel();

private:
	void CalcBoneAdj();
	void CalcBoneQuaternion(int frame, float s, mstudiobone_t *pbone, mstudioanim_t *panim, float *q);
	void CalcBonePosition(int frame, float s, mstudiobone_t *pbone, mstudioanim_t *panim, float *pos);
	void CalcRotations(vec3_t *pos, vec4_t *q, mstudioseqdesc_t *pseqdesc, mstudioanim_t *panim, float f);
	mstudioanim_t *GetAnim(mstudioseqdesc_t *pseqdesc);
	void SlerpBones(vec4_t q1[], vec3_t pos1[], vec4_t q2[], vec3_t pos2[], float s);
	void SetUpBones();
	void DrawPoints();
	void Lighting(float *lv, int bone, int flags, vec3_t normal);
	void Chrome(int *pchrome, int bone, vec3_t normal);
	void SetupLighting();
	void SetupModel(int bodypart);
	void UploadTexture(mstudiotexture_t *ptexture, byte *data, byte *pal, unsigned int existingTexId = 0);

	static void *ReadFile(const char *path, long &size);
	studioseqhdr_t *LoadDemandSequence(const char *path);

	// Entity settings (only sequence/frame are exposed to RML for now).
	vec3_t m_origin;
	vec3_t m_angles;
	int m_sequence;
	float m_frame;
	int m_bodynum;
	int m_skinnum;
	byte m_controller[4];
	byte m_blending[2];
	byte m_mouth;

	// Internal data. All pointers below are owned allocations.
	studiohdr_t *m_pstudiohdr;
	mstudiomodel_t *m_pmodel;
	studiohdr_t *m_ptexturehdr;
	studioseqhdr_t *m_panimhdr[32];

	float m_adj[MAXSTUDIOCONTROLLERS];

	bool m_texturesUploaded;
	std::vector<unsigned int> m_pendingTextureDeletes;
	std::vector<int> m_origTextureOffsets;
	int m_topColor = -1;
	int m_bottomColor = -1;
	bool m_remapDirty = false;
};

} // namespace modelview
} // namespace rocketui

#endif // MKHL_MODELVIEWMODEL_H

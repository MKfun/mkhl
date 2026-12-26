#if defined _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#endif

#include "modelviewmodel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "FileSystem.h"
#include "tier0/dbg.h"
#include "tier2/tier2.h"
#include "tier1/strtools.h"

#include "glad/glad.h"

namespace rocketui
{
namespace modelview
{

namespace
{

const float kPi = 3.14159265358979323846f;

// World-space rendering scratch data, same layout as the original viewer.
vec3_t g_xformverts[MAXSTUDIOVERTS];
vec3_t g_lightvalues[MAXSTUDIOVERTS];
vec3_t *g_pxformverts;
vec3_t *g_pvlightvalues;

vec3_t g_lightvec;
vec3_t g_blightvec[MAXSTUDIOBONES];
int g_ambientlight;
int g_shadelight;
vec3_t g_lightcolor;

float g_bonetransform[MAXSTUDIOBONES][3][4];

int g_chrome[MAXSTUDIOVERTS][2];
int g_chromeage[MAXSTUDIOBONES];
vec3_t g_chromeup[MAXSTUDIOBONES];
vec3_t g_chromeright[MAXSTUDIOBONES];

int g_smodels_total;
vec3_t g_vright = {0.0f, 0.0f, 1.0f};
float g_lambert = 1.5f;

bool VectorCompare(const float *v1, const float *v2)
{
	return ((v1)[0]==(v2)[0] && (v1)[1]==(v2)[1] && (v1)[2]==(v2)[2]);
}

void VectorTransform(const float *in1, const float in2[3][4], float *out)
{
	out[0] = DotProduct(in1, in2[0]) + in2[0][3];
	out[1] = DotProduct(in1, in2[1]) + in2[1][3];
	out[2] = DotProduct(in1, in2[2]) + in2[2][3];
}

void VectorIRotate(const float *in1, const float in2[3][4], float *out)
{
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[1][0] + in1[2] * in2[2][0];
	out[1] = in1[0] * in2[0][1] + in1[1] * in2[1][1] + in1[2] * in2[2][1];
	out[2] = in1[0] * in2[0][2] + in1[1] * in2[1][2] + in1[2] * in2[2][2];
}

void ModelCrossProduct(const float *v1, const float *v2, float *cross)
{
	cross[0] = v1[1] * v2[2] - v1[2] * v2[1];
	cross[1] = v1[2] * v2[0] - v1[0] * v2[2];
	cross[2] = v1[0] * v2[1] - v1[1] * v2[0];
}

void AngleQuaternion(const float *angles, vec4_t quaternion)
{
	float	sr, sp, sy, cr, cp, cy;

	// if( studio )
	{
		SinCos( angles[ROLL] * 0.5f, &sy, &cy );
		SinCos( angles[YAW] * 0.5f, &sp, &cp );
		SinCos( angles[PITCH] * 0.5f, &sr, &cr );
	}
	// else
	// {
		// SinCos( DEG2RAD( angles[YAW] ) * 0.5f, &sy, &cy );
		// SinCos( DEG2RAD( angles[PITCH] ) * 0.5f, &sp, &cp );
		// SinCos( DEG2RAD( angles[ROLL] ) * 0.5f, &sr, &cr );
	// }

	quaternion[0] = sr * cp * cy - cr * sp * sy; // X
	quaternion[1] = cr * sp * cy + sr * cp * sy; // Y
	quaternion[2] = cr * cp * sy - sr * sp * cy; // Z
	quaternion[3] = cr * cp * cy + sr * sp * sy; // W
}

void QuaternionSlerp(vec4_t p, vec4_t q, float t, vec4_t qt)
{
	float a = 0.0f;
	float b = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		a += (p[i] - q[i]) * (p[i] - q[i]);
		b += (p[i] + q[i]) * (p[i] + q[i]);
	}

	if (a > b)
	{
		for (int i = 0; i < 4; i++)
			qt[i] = -q[i];
	}
	else
	{
		for (int i = 0; i < 4; i++)
			qt[i] = q[i];
	}

	float cosom = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3];
	float sclp, sclq;

	if ((1.0f + cosom) > 0.000001f)
	{
		if ((1.0f - cosom) > 0.000001f)
		{
			float omega = acos(cosom);
			float sinom = sin(omega);
			sclp = sin((1.0f - t) * omega) / sinom;
			sclq = sin(t * omega) / sinom;
		}
		else
		{
			sclp = 1.0f - t;
			sclq = t;
		}

		for (int i = 0; i < 4; i++)
		{
			qt[i] = sclp * p[i] + sclq * q[i];
		}
	}
	else
	{
		qt[0] = -q[1];
		qt[1] = q[0];
		qt[2] = -q[3];
		qt[3] = q[2];
		sclp = sin((1.0f - t) * (0.5f * M_PI_F));
		sclq = sin(t * (0.5f * M_PI_F));

		for (int i = 0; i < 3; i++)
		{
			qt[i] = sclp * p[i] + sclq * qt[i];
		}
	}
}

void QuaternionMatrix(const vec4_t quaternion, float (*matrix)[4])
{
	matrix[0][0] = 1.0f - 2.0f * quaternion[1] * quaternion[1] - 2.0f * quaternion[2] * quaternion[2];
	matrix[1][0] = 2.0f * quaternion[0] * quaternion[1] + 2.0f * quaternion[3] * quaternion[2];
	matrix[2][0] = 2.0f * quaternion[0] * quaternion[2] - 2.0f * quaternion[3] * quaternion[1];

	matrix[0][1] = 2.0f * quaternion[0] * quaternion[1] - 2.0f * quaternion[3] * quaternion[2];
	matrix[1][1] = 1.0f - 2.0f * quaternion[0] * quaternion[0] - 2.0f * quaternion[2] * quaternion[2];
	matrix[2][1] = 2.0f * quaternion[1] * quaternion[2] + 2.0f * quaternion[3] * quaternion[0];

	matrix[0][2] = 2.0f * quaternion[0] * quaternion[2] + 2.0f * quaternion[3] * quaternion[1];
	matrix[1][2] = 2.0f * quaternion[1] * quaternion[2] - 2.0f * quaternion[3] * quaternion[0];
	matrix[2][2] = 1.0f - 2.0f * quaternion[0] * quaternion[0] - 2.0f * quaternion[1] * quaternion[1];
}

void R_ConcatTransforms(const float in1[3][4], const float in2[3][4], float out[3][4])
{
	out[0][0] = in1[0][0] * in2[0][0] + in1[0][1] * in2[1][0] + in1[0][2] * in2[2][0];
	out[0][1] = in1[0][0] * in2[0][1] + in1[0][1] * in2[1][1] + in1[0][2] * in2[2][1];
	out[0][2] = in1[0][0] * in2[0][2] + in1[0][1] * in2[1][2] + in1[0][2] * in2[2][2];
	out[0][3] = in1[0][0] * in2[0][3] + in1[0][1] * in2[1][3] + in1[0][2] * in2[2][3] + in1[0][3];

	out[1][0] = in1[1][0] * in2[0][0] + in1[1][1] * in2[1][0] + in1[1][2] * in2[2][0];
	out[1][1] = in1[1][0] * in2[0][1] + in1[1][1] * in2[1][1] + in1[1][2] * in2[2][1];
	out[1][2] = in1[1][0] * in2[0][2] + in1[1][1] * in2[1][2] + in1[1][2] * in2[2][2];
	out[1][3] = in1[1][0] * in2[0][3] + in1[1][1] * in2[1][3] + in1[1][2] * in2[2][3] + in1[1][3];

	out[2][0] = in1[2][0] * in2[0][0] + in1[2][1] * in2[1][0] + in1[2][2] * in2[2][0];
	out[2][1] = in1[2][0] * in2[0][1] + in1[2][1] * in2[1][1] + in1[2][2] * in2[2][1];
	out[2][2] = in1[2][0] * in2[0][2] + in1[2][1] * in2[1][2] + in1[2][2] * in2[2][2];
	out[2][3] = in1[2][0] * in2[0][3] + in1[2][1] * in2[1][3] + in1[2][2] * in2[2][3] + in1[2][3];
}

std::string ReplaceFileSuffix(const std::string &path, const std::string &suffix)
{
	const size_t dot = path.find_last_of('.');
	const size_t slash = path.find_last_of("/\\");
	if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
		return path.substr(0, dot) + suffix;
	return path + suffix;
}

int ClampHue(int color)
{
	if (color < 0)
		return -1;
	if (color > 255)
		return 255;
	return color;
}

void PaletteHueReplace(byte *palRgb, int newHue, int startIdx, int endIdx)
{
	if (!palRgb || newHue < 0 || startIdx > endIdx)
		return;

	const float hue = static_cast<float>(newHue) * (360.0f / 255.0f);
	for (int i = startIdx; i <= endIdx; ++i)
	{
		float r = palRgb[i * 3 + 0];
		float g = palRgb[i * 3 + 1];
		float b = palRgb[i * 3 + 2];

		const float maxcol = std::max(r, std::max(g, b)) / 255.0f;
		const float mincol = std::min(r, std::min(g, b)) / 255.0f;

		const float val = maxcol;
		const float sat = (maxcol > 0.0f) ? ((maxcol - mincol) / maxcol) : 0.0f;
		const float baseMin = val * (1.0f - sat);

		if (hue <= 120.0f)
		{
			b = baseMin;
			if (hue < 60.0f)
			{
				r = val;
				g = baseMin + hue * (val - baseMin) / (120.0f - hue);
			}
			else
			{
				g = val;
				r = baseMin + (120.0f - hue) * (val - baseMin) / hue;
			}
		}
		else if (hue <= 240.0f)
		{
			r = baseMin;
			if (hue < 180.0f)
			{
				g = val;
				b = baseMin + (hue - 120.0f) * (val - baseMin) / (240.0f - hue);
			}
			else
			{
				b = val;
				g = baseMin + (240.0f - hue) * (val - baseMin) / (hue - 120.0f);
			}
		}
		else
		{
			g = baseMin;
			if (hue < 300.0f)
			{
				b = val;
				r = baseMin + (hue - 240.0f) * (val - baseMin) / (360.0f - hue);
			}
			else
			{
				r = val;
				b = baseMin + (360.0f - hue) * (val - baseMin) / (hue - 240.0f);
			}
		}

		palRgb[i * 3 + 0] = static_cast<byte>(std::max(0.0f, std::min(255.0f, r * 255.0f)));
		palRgb[i * 3 + 1] = static_cast<byte>(std::max(0.0f, std::min(255.0f, g * 255.0f)));
		palRgb[i * 3 + 2] = static_cast<byte>(std::max(0.0f, std::min(255.0f, b * 255.0f)));
	}
}

bool IsRemappableTexture(const char *name, int &topStart, int &topEnd, int &botStart, int &botEnd)
{
	if (!name || !name[0])
		return false;

	if (V_strnicmp(name, "DM_Base", 7) == 0)
	{
		topStart = 192;
		topEnd = 223;
		botStart = 160;
		botEnd = 191;
		return true;
	}

	if (V_strnicmp(name, "Remap", 5) == 0)
	{
		int low = 0, mid = 0, high = 0;
		const char *underscore = strchr(name, '_');
		if (underscore)
		{
			int count = sscanf(underscore + 1, "%d_%d_%d", &low, &mid, &high);
			if (count == 3)
			{
				topStart = std::max(0, std::min(255, low));
				topEnd = std::max(0, std::min(255, mid));
				botStart = std::max(0, std::min(255, mid + 1));
				botEnd = std::max(0, std::min(255, high));
				return true;
			}
			if (count == 2)
			{
				topStart = std::max(0, std::min(255, low));
				topEnd = std::max(0, std::min(255, mid));
				botStart = -1;
				botEnd = -2;
				return true;
			}
		}
	}

	return false;
}

} // namespace

StudioModel::StudioModel()
    : m_sequence(0), m_frame(0.0f), m_bodynum(0), m_skinnum(0),
      m_pstudiohdr(nullptr), m_pmodel(nullptr), m_ptexturehdr(nullptr), m_texturesUploaded(false)
{
	m_origin[0] = m_origin[1] = m_origin[2] = 0.0f;
	m_angles[0] = m_angles[1] = m_angles[2] = 0.0f;
	memset(m_controller, 0, sizeof(m_controller));
	memset(m_blending, 0, sizeof(m_blending));
	m_mouth = 0;
	memset(m_adj, 0, sizeof(m_adj));
	memset(m_panimhdr, 0, sizeof(m_panimhdr));
}

StudioModel::~StudioModel()
{
	Unload();
}

void *StudioModel::ReadFile(const char *path, long &size)
{
	size = 0;

	if (!g_pFullFileSystem || !path || !path[0])
		return nullptr;

	FileHandle_t file = g_pFullFileSystem->Open(path, "rb", "GAME");
	if (!file)
		return nullptr;

	const int fileSize = g_pFullFileSystem->Size(file);
	if (fileSize <= 0)
	{
		g_pFullFileSystem->Close(file);
		return nullptr;
	}

	void *buffer = malloc((size_t)fileSize);
	if (!buffer)
	{
		g_pFullFileSystem->Close(file);
		return nullptr;
	}

	const int bytesRead = g_pFullFileSystem->Read(buffer, fileSize, file);
	g_pFullFileSystem->Close(file);

	if (bytesRead != fileSize)
	{
		free(buffer);
		return nullptr;
	}

	size = fileSize;
	return buffer;
}

studioseqhdr_t *StudioModel::LoadDemandSequence(const char *path)
{
	long size = 0;
	void *buffer = ReadFile(path, size);
	return (studioseqhdr_t *)buffer;
}

bool StudioModel::Load(const char *modelName)
{
	Unload();

	if (!modelName || !modelName[0])
		return false;

	std::string path = modelName;
	std::replace(path.begin(), path.end(), '\\', '/');

	// Allow both "models/foo.mdl" and "models/foo".
	{
		const size_t slash = path.find_last_of('/');
		const size_t dot = path.find_last_of('.');
		if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
			path += ".mdl";
	}

	long size = 0;
	void *buffer = ReadFile(path.c_str(), size);
	if (!buffer)
	{
		Warning("[ModelView] Unable to open model '%s'\n", path.c_str());
		return false;
	}

	m_pstudiohdr = (studiohdr_t *)buffer;
	m_ptexturehdr = m_pstudiohdr;

	// Models can keep their textures in a separate <name>T.mdl file.
	if (m_pstudiohdr->numtextures == 0)
	{
		const std::string texturePath = ReplaceFileSuffix(path, "T.mdl");
		long textureSize = 0;
		void *textureBuffer = ReadFile(texturePath.c_str(), textureSize);
		if (!textureBuffer)
		{
			Warning("[ModelView] Unable to open texture file '%s'\n", texturePath.c_str());
			Unload();
			return false;
		}
		m_ptexturehdr = (studiohdr_t *)textureBuffer;
	}

	// Demand loaded sequence groups (<name>01.mdl, <name>02.mdl, ...).
	for (int i = 1; i < m_pstudiohdr->numseqgroups && i < 32; i++)
	{
		char suffix[16];
		snprintf(suffix, sizeof(suffix), "%02d.mdl", i);
		const std::string sequencePath = ReplaceFileSuffix(path, suffix);
		m_panimhdr[i] = LoadDemandSequence(sequencePath.c_str());
		if (!m_panimhdr[i])
			Warning("[ModelView] Unable to open sequence group '%s'\n", sequencePath.c_str());
	}

	m_sequence = 0;
	m_frame = 0.0f;

	// Neutral bone controller values. With the default zeroed controller
	// bytes, controllers whose range does not include zero (for example the
	// torso yaw of player models) would apply their start angle and twist the
	// model around the waist.
	for (int i = 0; i < 4; i++)
		SetController(i, 0.0f);
	SetMouth(0.0f);

	m_origTextureOffsets.clear();
	if (m_ptexturehdr && m_ptexturehdr->textureindex != 0 && m_ptexturehdr->numtextures > 0)
	{
		mstudiotexture_t *ptexture = (mstudiotexture_t *)((byte *)m_ptexturehdr + m_ptexturehdr->textureindex);
		m_origTextureOffsets.reserve((size_t)m_ptexturehdr->numtextures);
		for (int i = 0; i < m_ptexturehdr->numtextures; i++)
			m_origTextureOffsets.push_back(ptexture[i].index);
	}
	m_remapDirty = (m_topColor >= 0 || m_bottomColor >= 0);

	return true;
}

void StudioModel::Unload()
{
	// Textures are GL objects; remember them so the element can release them
	// during a frame where a GL context is current.
	if (m_texturesUploaded && m_ptexturehdr && m_ptexturehdr->textureindex != 0 && m_ptexturehdr->numtextures > 0)
	{
		mstudiotexture_t *ptexture = (mstudiotexture_t *)((byte *)m_ptexturehdr + m_ptexturehdr->textureindex);
		for (int i = 0; i < m_ptexturehdr->numtextures; i++)
		{
			if (ptexture[i].index > 0)
				m_pendingTextureDeletes.push_back((unsigned int)ptexture[i].index);
		}
	}
	m_texturesUploaded = false;

	for (int i = 1; i < 32; i++)
	{
		if (m_panimhdr[i])
		{
			free(m_panimhdr[i]);
			m_panimhdr[i] = nullptr;
		}
	}

	if (m_ptexturehdr && m_ptexturehdr != m_pstudiohdr)
		free(m_ptexturehdr);
	m_ptexturehdr = nullptr;

	if (m_pstudiohdr)
		free(m_pstudiohdr);
	m_pstudiohdr = nullptr;

	m_pmodel = nullptr;
	m_sequence = 0;
	m_frame = 0.0f;
	m_origTextureOffsets.clear();
}

void StudioModel::SetRemapColors(int topColor, int bottomColor)
{
	const int clampedTop = ClampHue(topColor);
	const int clampedBottom = ClampHue(bottomColor);
	if (clampedTop == m_topColor && clampedBottom == m_bottomColor)
		return;

	m_topColor = clampedTop;
	m_bottomColor = clampedBottom;
	m_remapDirty = true;
}

void StudioModel::FlushPendingTextureDeletes()
{
	if (m_pendingTextureDeletes.empty())
		return;

	glDeleteTextures((GLsizei)m_pendingTextureDeletes.size(), m_pendingTextureDeletes.data());
	m_pendingTextureDeletes.clear();
}

void StudioModel::UploadTexture(mstudiotexture_t *ptexture, byte *data, byte *pal, unsigned int existingTexId)
{
	if (!ptexture || !data || !pal || ptexture->width <= 0 || ptexture->height <= 0)
		return;

	byte remappedPal[768];
	memcpy(remappedPal, pal, sizeof(remappedPal));
	if (m_topColor >= 0 || m_bottomColor >= 0)
	{
		int topStart = 0, topEnd = -1, botStart = 0, botEnd = -1;
		if (IsRemappableTexture(ptexture->name, topStart, topEnd, botStart, botEnd))
		{
			if (m_topColor >= 0 && topStart <= topEnd)
				PaletteHueReplace(remappedPal, m_topColor, topStart, topEnd);
			if (m_bottomColor >= 0 && botStart <= botEnd)
				PaletteHueReplace(remappedPal, m_bottomColor, botStart, botEnd);
		}
	}

	int outwidth = 1;
	while (outwidth < ptexture->width)
		outwidth <<= 1;
	if (outwidth > 256)
		outwidth = 256;

	int outheight = 1;
	while (outheight < ptexture->height)
		outheight <<= 1;
	if (outheight > 256)
		outheight = 256;

	byte *tex = (byte *)malloc((size_t)(outwidth * outheight * 4));
	if (!tex)
		return;

	int row1[256], row2[256], col1[256], col2[256];

	for (int i = 0; i < outwidth; i++)
	{
		col1[i] = (int)((i + 0.25) * (ptexture->width / (float)outwidth));
		col2[i] = (int)((i + 0.75) * (ptexture->width / (float)outwidth));
	}

	for (int i = 0; i < outheight; i++)
	{
		row1[i] = (int)((i + 0.25) * (ptexture->height / (float)outheight)) * ptexture->width;
		row2[i] = (int)((i + 0.75) * (ptexture->height / (float)outheight)) * ptexture->width;
	}

	// Scale and convert the paletted image to 32 bit RGBA.
	byte *out = tex;
	for (int i = 0; i < outheight; i++)
	{
		for (int j = 0; j < outwidth; j++, out += 4)
		{
			const byte *pix1 = &remappedPal[data[row1[i] + col1[j]] * 3];
			const byte *pix2 = &remappedPal[data[row1[i] + col2[j]] * 3];
			const byte *pix3 = &remappedPal[data[row2[i] + col1[j]] * 3];
			const byte *pix4 = &remappedPal[data[row2[i] + col2[j]] * 3];

			out[0] = (pix1[0] + pix2[0] + pix3[0] + pix4[0]) >> 2;
			out[1] = (pix1[1] + pix2[1] + pix3[1] + pix4[1]) >> 2;
			out[2] = (pix1[2] + pix2[2] + pix3[2] + pix4[2]) >> 2;
			out[3] = 0xFF;
		}
	}

	GLuint textureId = (GLuint)existingTexId;
	if (textureId == 0)
		glGenTextures(1, &textureId);
	glBindTexture(GL_TEXTURE_2D, textureId);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, outwidth, outheight, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	ptexture->index = (int)textureId;

	free(tex);
}

void StudioModel::EnsureTextures()
{
	if (!m_ptexturehdr)
		return;

	if (m_texturesUploaded && !m_remapDirty)
		return;

	const bool firstUpload = !m_texturesUploaded;
	m_texturesUploaded = true;
	m_remapDirty = false;

	if (m_ptexturehdr->textureindex == 0 || m_ptexturehdr->numtextures <= 0)
		return;

	byte *pin = (byte *)m_ptexturehdr;
	mstudiotexture_t *ptexture = (mstudiotexture_t *)(pin + m_ptexturehdr->textureindex);

	for (int i = 0; i < m_ptexturehdr->numtextures; i++)
	{
		if (i >= (int)m_origTextureOffsets.size())
			break;

		const int origOffset = m_origTextureOffsets[i];
		if (!firstUpload)
		{
			int topStart = 0, topEnd = -1, botStart = 0, botEnd = -1;
			if (!IsRemappableTexture(ptexture[i].name, topStart, topEnd, botStart, botEnd))
				continue;
		}

		const unsigned int existingTexId = firstUpload ? 0u : (unsigned int)ptexture[i].index;
		UploadTexture(&ptexture[i], pin + origOffset, pin + ptexture[i].width * ptexture[i].height + origOffset, existingTexId);
	}
}

void StudioModel::CalcBoneAdj()
{
	mstudiobonecontroller_t *pbonecontroller =
	    (mstudiobonecontroller_t *)((byte *)m_pstudiohdr + m_pstudiohdr->bonecontrollerindex);

	for (int j = 0; j < m_pstudiohdr->numbonecontrollers; j++)
	{
		const int i = pbonecontroller[j].index;
		float value;

		if (i <= 3)
		{
			if (pbonecontroller[j].type & STUDIO_RLOOP)
			{
				value = m_controller[i] * (360.0f / 256.0f) + pbonecontroller[j].start;
			}
			else
			{
				value = m_controller[i] / 255.0f;
				if (value < 0)
					value = 0;
				if (value > 1.0f)
					value = 1.0f;
				value = (1.0f - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
			}
		}
		else
		{
			value = m_mouth / 64.0f;
			if (value > 1.0f)
				value = 1.0f;
			value = (1.0f - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
		}

		switch (pbonecontroller[j].type & STUDIO_TYPES)
		{
		case STUDIO_XR:
		case STUDIO_YR:
		case STUDIO_ZR:
			m_adj[j] = value * (kPi / 180.0f);
			break;
		case STUDIO_X:
		case STUDIO_Y:
		case STUDIO_Z:
			m_adj[j] = value;
			break;
		}
	}
}

void StudioModel::CalcBoneQuaternion(int frame, float s, mstudiobone_t *pbone, mstudioanim_t *panim, float *q)
{
	vec4_t q1, q2;
	vec3_t angle1, angle2;

	for (int j = 0; j < 3; j++)
	{
		if (panim->offset[j + 3] == 0)
		{
			angle2[j] = angle1[j] = pbone->value[j + 3]; // default
		}
		else
		{
			mstudioanimvalue_t *panimvalue = (mstudioanimvalue_t *)((byte *)panim + panim->offset[j + 3]);
			int k = frame;
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
			}

			if (panimvalue->num.valid > k)
			{
				angle1[j] = panimvalue[k + 1].value;

				if (panimvalue->num.valid > k + 1)
					angle2[j] = panimvalue[k + 2].value;
				else
				{
					if (panimvalue->num.total > k + 1)
						angle2[j] = angle1[j];
					else
						angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
				}
			}
			else
			{
				angle1[j] = panimvalue[panimvalue->num.valid].value;
				if (panimvalue->num.total > k + 1)
					angle2[j] = angle1[j];
				else
					angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
			}

			angle1[j] = pbone->value[j + 3] + angle1[j] * pbone->scale[j + 3];
			angle2[j] = pbone->value[j + 3] + angle2[j] * pbone->scale[j + 3];
		}

		if (pbone->bonecontroller[j + 3] != -1)
		{
			angle1[j] += m_adj[pbone->bonecontroller[j + 3]];
			angle2[j] += m_adj[pbone->bonecontroller[j + 3]];
		}
	}

	if (!VectorCompare(angle1, angle2))
	{
		AngleQuaternion(angle1, q1);
		AngleQuaternion(angle2, q2);
		QuaternionSlerp(q1, q2, s, q);
	}
	else
	{
		AngleQuaternion(angle1, q);
	}
}

void StudioModel::CalcBonePosition(int frame, float s, mstudiobone_t *pbone, mstudioanim_t *panim, float *pos)
{
	for (int j = 0; j < 3; j++)
	{
		pos[j] = pbone->value[j]; // default
		if (panim->offset[j] != 0)
		{
			mstudioanimvalue_t *panimvalue = (mstudioanimvalue_t *)((byte *)panim + panim->offset[j]);

			int k = frame;
			// find span of values that includes the frame we want
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
			}

			// if we're inside the span
			if (panimvalue->num.valid > k)
			{
				// and there's more data in the span
				if (panimvalue->num.valid > k + 1)
					pos[j] += (panimvalue[k + 1].value * (1.0f - s) + s * panimvalue[k + 2].value) * pbone->scale[j];
				else
					pos[j] += panimvalue[k + 1].value * pbone->scale[j];
			}
			else
			{
				// are we at the end of the repeating values section and there's another section with data?
				if (panimvalue->num.total <= k + 1)
					pos[j] += (panimvalue[panimvalue->num.valid].value * (1.0f - s) + s * panimvalue[panimvalue->num.valid + 2].value) * pbone->scale[j];
				else
					pos[j] += panimvalue[panimvalue->num.valid].value * pbone->scale[j];
			}
		}
		if (pbone->bonecontroller[j] != -1)
			pos[j] += m_adj[pbone->bonecontroller[j]];
	}
}

void StudioModel::CalcRotations(vec3_t *pos, vec4_t *q, mstudioseqdesc_t *pseqdesc, mstudioanim_t *panim, float f)
{
	const int frame = (int)f;
	const float s = (f - frame);

	// add in programatic controllers
	CalcBoneAdj();

	mstudiobone_t *pbone = (mstudiobone_t *)((byte *)m_pstudiohdr + m_pstudiohdr->boneindex);
	for (int i = 0; i < m_pstudiohdr->numbones; i++, pbone++, panim++)
	{
		CalcBoneQuaternion(frame, s, pbone, panim, q[i]);
		CalcBonePosition(frame, s, pbone, panim, pos[i]);
	}

	if (pseqdesc->motiontype & STUDIO_X)
		pos[pseqdesc->motionbone][0] = 0.0f;
	if (pseqdesc->motiontype & STUDIO_Y)
		pos[pseqdesc->motionbone][1] = 0.0f;
	if (pseqdesc->motiontype & STUDIO_Z)
		pos[pseqdesc->motionbone][2] = 0.0f;
}

mstudioanim_t *StudioModel::GetAnim(mstudioseqdesc_t *pseqdesc)
{
	mstudioseqgroup_t *pseqgroup =
	    (mstudioseqgroup_t *)((byte *)m_pstudiohdr + m_pstudiohdr->seqgroupindex) + pseqdesc->seqgroup;

	if (pseqdesc->seqgroup == 0)
		return (mstudioanim_t *)((byte *)m_pstudiohdr + pseqgroup->unused2 + pseqdesc->animindex);

	if (pseqdesc->seqgroup < 32 && m_panimhdr[pseqdesc->seqgroup])
		return (mstudioanim_t *)((byte *)m_panimhdr[pseqdesc->seqgroup] + pseqdesc->animindex);

	return nullptr;
}

void StudioModel::SlerpBones(vec4_t q1[], vec3_t pos1[], vec4_t q2[], vec3_t pos2[], float s)
{
	if (s < 0)
		s = 0;
	else if (s > 1.0f)
		s = 1.0f;

	const float s1 = 1.0f - s;

	for (int i = 0; i < m_pstudiohdr->numbones; i++)
	{
		vec4_t q3;
		QuaternionSlerp(q1[i], q2[i], s, q3);
		q1[i][0] = q3[0];
		q1[i][1] = q3[1];
		q1[i][2] = q3[2];
		q1[i][3] = q3[3];
		pos1[i][0] = pos1[i][0] * s1 + pos2[i][0] * s;
		pos1[i][1] = pos1[i][1] * s1 + pos2[i][1] * s;
		pos1[i][2] = pos1[i][2] * s1 + pos2[i][2] * s;
	}
}

void StudioModel::AdvanceFrame(float dt)
{
	if (!m_pstudiohdr)
		return;

	mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)m_pstudiohdr + m_pstudiohdr->seqindex) + m_sequence;

	if (dt > 0.1f)
		dt = 0.1f;
	m_frame += dt * pseqdesc->fps;

	if (pseqdesc->numframes <= 1)
	{
		m_frame = 0;
	}
	else
	{
		// wrap
		m_frame -= (int)(m_frame / (pseqdesc->numframes - 1)) * (pseqdesc->numframes - 1);
	}
}

int StudioModel::SetSequence(int iSequence)
{
	if (!m_pstudiohdr)
		return 0;

	if (iSequence >= m_pstudiohdr->numseq)
		iSequence = 0;
	if (iSequence < 0)
		iSequence = m_pstudiohdr->numseq - 1;

	m_sequence = iSequence;
	m_frame = 0;

	return m_sequence;
}

void StudioModel::SetController(int iController, float flValue)
{
	if (!m_pstudiohdr || iController < 0 || iController >= 4)
		return;

	mstudiobonecontroller_t *pbonecontroller =
	    (mstudiobonecontroller_t *)((byte *)m_pstudiohdr + m_pstudiohdr->bonecontrollerindex);

	int i;
	for (i = 0; i < m_pstudiohdr->numbonecontrollers; i++, pbonecontroller++)
	{
		if (pbonecontroller->index == iController)
			break;
	}
	if (i >= m_pstudiohdr->numbonecontrollers)
		return;

	// Wrap 0..360 if it is a rotational controller.
	if (pbonecontroller->type & (STUDIO_XR | STUDIO_YR | STUDIO_ZR))
	{
		// Ugly hack, invert value if end < start.
		if (pbonecontroller->end < pbonecontroller->start)
			flValue = -flValue;

		if (pbonecontroller->start + 359.0f >= pbonecontroller->end)
		{
			if (flValue > ((pbonecontroller->start + pbonecontroller->end) / 2.0f) + 180.0f)
				flValue = flValue - 360.0f;
			if (flValue < ((pbonecontroller->start + pbonecontroller->end) / 2.0f) - 180.0f)
				flValue = flValue + 360.0f;
		}
		else
		{
			if (flValue > 360.0f)
				flValue = flValue - (int)(flValue / 360.0f) * 360.0f;
			else if (flValue < 0.0f)
				flValue = flValue + (int)((flValue / -360.0f) + 1.0f) * 360.0f;
		}
	}

	if (pbonecontroller->end == pbonecontroller->start)
	{
		m_controller[iController] = 0;
		return;
	}

	int setting = (int)(255 * (flValue - pbonecontroller->start) / (pbonecontroller->end - pbonecontroller->start));
	if (setting < 0)
		setting = 0;
	if (setting > 255)
		setting = 255;

	m_controller[iController] = (byte)setting;
}

void StudioModel::SetMouth(float flValue)
{
	if (!m_pstudiohdr)
		return;

	mstudiobonecontroller_t *pbonecontroller =
	    (mstudiobonecontroller_t *)((byte *)m_pstudiohdr + m_pstudiohdr->bonecontrollerindex);

	int i;
	for (i = 0; i < m_pstudiohdr->numbonecontrollers; i++, pbonecontroller++)
	{
		if (pbonecontroller->index == 4)
			break;
	}
	if (i >= m_pstudiohdr->numbonecontrollers)
	{
		m_mouth = 0;
		return;
	}

	if (pbonecontroller->type & (STUDIO_XR | STUDIO_YR | STUDIO_ZR))
	{
		if (pbonecontroller->end < pbonecontroller->start)
			flValue = -flValue;

		if (pbonecontroller->start + 359.0f >= pbonecontroller->end)
		{
			if (flValue > ((pbonecontroller->start + pbonecontroller->end) / 2.0f) + 180.0f)
				flValue = flValue - 360.0f;
			if (flValue < ((pbonecontroller->start + pbonecontroller->end) / 2.0f) - 180.0f)
				flValue = flValue + 360.0f;
		}
	}

	if (pbonecontroller->end == pbonecontroller->start)
	{
		m_mouth = 0;
		return;
	}

	int setting = (int)(64 * (flValue - pbonecontroller->start) / (pbonecontroller->end - pbonecontroller->start));
	if (setting < 0)
		setting = 0;
	if (setting > 64)
		setting = 64;

	m_mouth = (byte)setting;
}

void StudioModel::SetBlending(int iBlender, float flValue)
{
	if (!m_pstudiohdr || iBlender < 0 || iBlender >= 2)
		return;

	mstudioseqdesc_t *pseqdesc =
	    (mstudioseqdesc_t *)((byte *)m_pstudiohdr + m_pstudiohdr->seqindex) + m_sequence;

	if (pseqdesc->blendtype[iBlender] == 0)
		return;

	if (pseqdesc->blendtype[iBlender] & (STUDIO_XR | STUDIO_YR | STUDIO_ZR))
	{
		if (pseqdesc->blendend[iBlender] < pseqdesc->blendstart[iBlender])
			flValue = -flValue;

		if (pseqdesc->blendstart[iBlender] + 359.0f >= pseqdesc->blendend[iBlender])
		{
			if (flValue > ((pseqdesc->blendstart[iBlender] + pseqdesc->blendend[iBlender]) / 2.0f) + 180.0f)
				flValue = flValue - 360.0f;
			if (flValue < ((pseqdesc->blendstart[iBlender] + pseqdesc->blendend[iBlender]) / 2.0f) - 180.0f)
				flValue = flValue + 360.0f;
		}
	}

	if (pseqdesc->blendend[iBlender] == pseqdesc->blendstart[iBlender])
	{
		m_blending[iBlender] = 0;
		return;
	}

	int setting = (int)(255 * (flValue - pseqdesc->blendstart[iBlender]) /
	                    (pseqdesc->blendend[iBlender] - pseqdesc->blendstart[iBlender]));
	if (setting < 0)
		setting = 0;
	if (setting > 255)
		setting = 255;

	m_blending[iBlender] = (byte)setting;
}

int StudioModel::SetSequenceByName(const char *name)
{
	if (!m_pstudiohdr || !name || !name[0])
		return -1;

	mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)m_pstudiohdr + m_pstudiohdr->seqindex);

	for (int i = 0; i < m_pstudiohdr->numseq; i++)
	{
		char label[33];
		memcpy(label, pseqdesc[i].label, 32);
		label[32] = '\0';

		if (V_stricmp(label, name) == 0)
		{
			SetSequence(i);
			return i;
		}
	}

	char *end = nullptr;
	const long numeric = strtol(name, &end, 10);
	if (end && end != name && *end == '\0' && numeric >= 0 && numeric < m_pstudiohdr->numseq)
	{
		SetSequence((int)numeric);
		return (int)numeric;
	}

	return -1;
}

void StudioModel::SetUpBones()
{
	if (!m_pstudiohdr)
		return;

	mstudiobone_t *pbones;
	mstudioseqdesc_t *pseqdesc;
	mstudioanim_t *panim;

	vec3_t pos[MAXSTUDIOBONES];
	vec4_t q[MAXSTUDIOBONES];
	vec3_t pos2[MAXSTUDIOBONES];
	vec4_t q2[MAXSTUDIOBONES];
	vec3_t pos3[MAXSTUDIOBONES];
	vec4_t q3[MAXSTUDIOBONES];
	vec3_t pos4[MAXSTUDIOBONES];
	vec4_t q4[MAXSTUDIOBONES];

	if (m_sequence >= m_pstudiohdr->numseq)
		m_sequence = 0;

	pseqdesc = (mstudioseqdesc_t *)((byte *)m_pstudiohdr + m_pstudiohdr->seqindex) + m_sequence;

	panim = GetAnim(pseqdesc);
	if (!panim)
		return;

	CalcRotations(pos, q, pseqdesc, panim, m_frame);

	if (pseqdesc->numblends > 1)
	{
		float s;

		panim += m_pstudiohdr->numbones;
		CalcRotations(pos2, q2, pseqdesc, panim, m_frame);
		s = m_blending[0] / 255.0f;

		SlerpBones(q, pos, q2, pos2, s);

		if (pseqdesc->numblends == 4)
		{
			panim += m_pstudiohdr->numbones;
			CalcRotations(pos3, q3, pseqdesc, panim, m_frame);

			panim += m_pstudiohdr->numbones;
			CalcRotations(pos4, q4, pseqdesc, panim, m_frame);

			s = m_blending[0] / 255.0f;
			SlerpBones(q3, pos3, q4, pos4, s);

			s = m_blending[1] / 255.0f;
			SlerpBones(q, pos, q3, pos3, s);
		}
	}

	pbones = (mstudiobone_t *)((byte *)m_pstudiohdr + m_pstudiohdr->boneindex);

	for (int i = 0; i < m_pstudiohdr->numbones; i++)
	{
		float bonematrix[3][4];
		QuaternionMatrix(q[i], bonematrix);

		bonematrix[0][3] = pos[i][0];
		bonematrix[1][3] = pos[i][1];
		bonematrix[2][3] = pos[i][2];

		if (pbones[i].parent == -1)
			memcpy(g_bonetransform[i], bonematrix, sizeof(float) * 12);
		else
			R_ConcatTransforms(g_bonetransform[pbones[i].parent], bonematrix, g_bonetransform[i]);
	}
}

void StudioModel::Lighting(float *lv, int bone, int flags, vec3_t normal)
{
	float illum = (float)g_ambientlight;

	if (flags & STUDIO_NF_FLATSHADE)
	{
		illum += g_shadelight * 0.8f;
	}
	else
	{
		float lightcos = DotProduct(normal, g_blightvec[bone]); // -1 colinear, 1 opposite

		if (lightcos > 1.0f)
			lightcos = 1.0f;

		illum += g_shadelight;

		float r = g_lambert;
		if (r <= 1.0f)
			r = 1.0f;

		lightcos = (lightcos + (r - 1.0f)) / r; // modified hemispherical lighting
		if (lightcos > 0.0f)
			illum -= g_shadelight * lightcos;

		if (illum <= 0)
			illum = 0;
	}

	if (illum > 255)
		illum = 255;
	*lv = illum / 255.0f; // Light from 0 to 1.0
}

void StudioModel::Chrome(int *pchrome, int bone, vec3_t normal)
{
	if (g_chromeage[bone] != g_smodels_total)
	{
		// calculate vectors from the viewer to the bone
		vec3_t chromeupvec;
		vec3_t chromerightvec;
		vec3_t tmp;

		VectorScale(m_origin, -1, tmp);
		tmp[0] += g_bonetransform[bone][0][3];
		tmp[1] += g_bonetransform[bone][1][3];
		tmp[2] += g_bonetransform[bone][2][3];
		VectorNormalize(tmp);
		ModelCrossProduct(tmp, g_vright, chromeupvec);
		VectorNormalize(chromeupvec);
		ModelCrossProduct(tmp, chromeupvec, chromerightvec);
		VectorNormalize(chromerightvec);

		VectorIRotate(chromeupvec, g_bonetransform[bone], g_chromeup[bone]);
		VectorIRotate(chromerightvec, g_bonetransform[bone], g_chromeright[bone]);

		g_chromeage[bone] = g_smodels_total;
	}

	float n = DotProduct(normal, g_chromeright[bone]);
	pchrome[0] = (int)((n + 1.0f) * 32);

	n = DotProduct(normal, g_chromeup[bone]);
	pchrome[1] = (int)((n + 1.0f) * 32);
}

void StudioModel::SetupLighting()
{
	g_ambientlight = 32;
	g_shadelight = 192;

	g_lightvec[0] = 0;
	g_lightvec[1] = 0;
	g_lightvec[2] = -1.0f;

	g_lightcolor[0] = 1.0f;
	g_lightcolor[1] = 1.0f;
	g_lightcolor[2] = 1.0f;

	// TODO: only do it for bones that actually have textures
	for (int i = 0; i < m_pstudiohdr->numbones; i++)
		VectorIRotate(g_lightvec, g_bonetransform[i], g_blightvec[i]);
}

void StudioModel::SetupModel(int bodypart)
{
	if (bodypart > m_pstudiohdr->numbodyparts)
		bodypart = 0;

	mstudiobodyparts_t *pbodypart =
	    (mstudiobodyparts_t *)((byte *)m_pstudiohdr + m_pstudiohdr->bodypartindex) + bodypart;

	int index = m_bodynum / pbodypart->base;
	index = index % pbodypart->nummodels;

	m_pmodel = (mstudiomodel_t *)((byte *)m_pstudiohdr + pbodypart->modelindex) + index;
}

void StudioModel::DrawModel()
{
	if (!m_pstudiohdr || !m_ptexturehdr || m_pstudiohdr->numbodyparts == 0)
		return;

	g_smodels_total++; // render data cache cookie

	g_pxformverts = &g_xformverts[0];
	g_pvlightvalues = &g_lightvalues[0];

	glPushMatrix();

	glTranslatef(m_origin[0], m_origin[1], m_origin[2]);

	glRotatef(m_angles[1], 0, 0, 1);
	glRotatef(m_angles[0], 0, 1, 0);
	glRotatef(m_angles[2], 1, 0, 0);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	// Centre the animation blending for the current sequence. A zeroed blend
	// value picks a corner of a multi-blend sequence, which visibly bends the
	// torso and limbs.
	SetBlending(0, 0.0f);
	SetBlending(1, 0.0f);

	SetUpBones();
	SetupLighting();

	for (int i = 0; i < m_pstudiohdr->numbodyparts; i++)
	{
		SetupModel(i);
		DrawPoints();
	}

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

	glPopMatrix();
}

void StudioModel::DrawPoints()
{
	if (!m_pmodel || !m_ptexturehdr)
		return;

	byte *pvertbone = ((byte *)m_pstudiohdr + m_pmodel->vertinfoindex);
	byte *pnormbone = ((byte *)m_pstudiohdr + m_pmodel->norminfoindex);
	mstudiotexture_t *ptexture = (mstudiotexture_t *)((byte *)m_ptexturehdr + m_ptexturehdr->textureindex);

	mstudiomesh_t *pmesh = (mstudiomesh_t *)((byte *)m_pstudiohdr + m_pmodel->meshindex);

	vec3_t *pstudioverts = (vec3_t *)((byte *)m_pstudiohdr + m_pmodel->vertindex);
	vec3_t *pstudionorms = (vec3_t *)((byte *)m_pstudiohdr + m_pmodel->normindex);

	short *pskinref = (short *)((byte *)m_ptexturehdr + m_ptexturehdr->skinindex);
	if (m_skinnum != 0 && m_skinnum < m_ptexturehdr->numskinfamilies)
		pskinref += (m_skinnum * m_ptexturehdr->numskinref);

	for (int i = 0; i < m_pmodel->numverts; i++)
		VectorTransform(pstudioverts[i], g_bonetransform[pvertbone[i]], g_pxformverts[i]);

	// clip and draw all triangles
	float *lv = (float *)g_pvlightvalues;
	for (int j = 0; j < m_pmodel->nummesh; j++)
	{
		const int flags = ptexture[pskinref[pmesh[j].skinref]].flags;
		for (int i = 0; i < pmesh[j].numnorms; i++, lv += 3, pstudionorms++, pnormbone++)
		{
			float lv_tmp;
			Lighting(&lv_tmp, *pnormbone, flags, (float *)pstudionorms);

			// FIX: move this check out of the inner loop
			if (flags & STUDIO_NF_CHROME)
				Chrome(g_chrome[(float(*)[3])lv - g_pvlightvalues], *pnormbone, (float *)pstudionorms);

			lv[0] = lv_tmp * g_lightcolor[0];
			lv[1] = lv_tmp * g_lightcolor[1];
			lv[2] = lv_tmp * g_lightcolor[2];
		}
	}

	glCullFace(GL_FRONT);

	for (int j = 0; j < m_pmodel->nummesh; j++)
	{
		pmesh = (mstudiomesh_t *)((byte *)m_pstudiohdr + m_pmodel->meshindex) + j;
		short *ptricmds = (short *)((byte *)m_pstudiohdr + pmesh->triindex);

		const float s = 1.0f / (float)ptexture[pskinref[pmesh->skinref]].width;
		const float t = 1.0f / (float)ptexture[pskinref[pmesh->skinref]].height;

		glBindTexture(GL_TEXTURE_2D, (GLuint)ptexture[pskinref[pmesh->skinref]].index);

		if (ptexture[pskinref[pmesh->skinref]].flags & STUDIO_NF_CHROME)
		{
			int i;
			while ((i = *(ptricmds++)))
			{
				if (i < 0)
				{
					glBegin(GL_TRIANGLE_FAN);
					i = -i;
				}
				else
				{
					glBegin(GL_TRIANGLE_STRIP);
				}

				for (; i > 0; i--, ptricmds += 4)
				{
					glTexCoord2f(g_chrome[ptricmds[1]][0] * s, g_chrome[ptricmds[1]][1] * t);

					lv = g_pvlightvalues[ptricmds[1]];
					glColor4f(lv[0], lv[1], lv[2], 1.0f);

					float *av = g_pxformverts[ptricmds[0]];
					glVertex3f(av[0], av[1], av[2]);
				}
				glEnd();
			}
		}
		else
		{
			int i;
			while ((i = *(ptricmds++)))
			{
				if (i < 0)
				{
					glBegin(GL_TRIANGLE_FAN);
					i = -i;
				}
				else
				{
					glBegin(GL_TRIANGLE_STRIP);
				}

				for (; i > 0; i--, ptricmds += 4)
				{
					glTexCoord2f(ptricmds[2] * s, ptricmds[3] * t);

					lv = g_pvlightvalues[ptricmds[1]];
					glColor4f(lv[0], lv[1], lv[2], 1.0f);

					float *av = g_pxformverts[ptricmds[0]];
					glVertex3f(av[0], av[1], av[2]);
				}
				glEnd();
			}
		}
	}
}

} // namespace modelview
} // namespace rocketui

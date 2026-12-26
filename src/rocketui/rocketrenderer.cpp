#include "rocketrenderer.h"
#include <algorithm>
#include <string>
#include <string.h>
#include <math.h>
#include <map>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "rocket_steam.h"
#include "rocket_sdl.h"
#include "FileSystem.h"
#include "tier0/dbg.h"
#include "tier0/platform.h"
#include "tier1/strtools.h"
#include "tier2/tier2.h"
#include <steam/steam_api.h>

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/Platform.h>
#include <RmlUi/Core/SystemInterface.h>

#if defined _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if _MSC_VER >= 1500
#pragma push_macro("ARRAYSIZE")
#ifdef ARRAYSIZE
#undef ARRAYSIZE
#endif
#define HSPRITE WINDOWS_HSPRITE
#endif
#pragma comment(lib, "opengl32.lib")
#define GL_GLEXT_PROTOTYPES 1
#include <windows.h>
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#include "glad/glad.h"
#elif defined POSIX
#include "glad/glad.h"
#ifdef None
#undef None
#endif
#endif

// --- FBO & Shader Definitions ---
#define BLUR_SIZE 9
#define BLUR_NUM_WEIGHTS ((BLUR_SIZE + 1) / 2)

static const char* shader_frag_passthrough = "#version 120\n"
"uniform sampler2D _tex;\n"
"void main() {\n"
"    gl_FragColor = texture2D(_tex, gl_TexCoord[0].st);\n"
"}\n";

static const char* shader_frag_color_matrix = "#version 120\n"
"uniform sampler2D _tex;\n"
"uniform mat4 _color_matrix;\n"
"void main() {\n"
"    vec4 texColor = texture2D(_tex, gl_TexCoord[0].st);\n"
"    vec3 transformedColor = vec3(_color_matrix * texColor);\n"
"    gl_FragColor = vec4(transformedColor, texColor.a);\n"
"}\n";

static const char* shader_frag_blur = "#version 120\n"
"uniform sampler2D _tex;\n"
"uniform vec2 _texelOffset;\n"
"uniform float _weights[5];\n"
"void main() {\n"
"    vec2 st = gl_TexCoord[0].st;\n"
"    vec4 color = texture2D(_tex, st) * _weights[0];\n"
"    color += (texture2D(_tex, st + _texelOffset)       + texture2D(_tex, st - _texelOffset))       * _weights[1];\n"
"    color += (texture2D(_tex, st + 2.0 * _texelOffset) + texture2D(_tex, st - 2.0 * _texelOffset)) * _weights[2];\n"
"    color += (texture2D(_tex, st + 3.0 * _texelOffset) + texture2D(_tex, st - 3.0 * _texelOffset)) * _weights[3];\n"
"    color += (texture2D(_tex, st + 4.0 * _texelOffset) + texture2D(_tex, st - 4.0 * _texelOffset)) * _weights[4];\n"
"    gl_FragColor = color;\n"
"}\n";

static const char* shader_frag_drop_shadow = "#version 120\n"
"uniform sampler2D _tex;\n"
"uniform vec4 _color;\n"
"void main() {\n"
"    gl_FragColor = texture2D(_tex, gl_TexCoord[0].st).a * _color;\n"
"}\n";

static const char* shader_frag_blend_mask = "#version 120\n"
"uniform sampler2D _tex;\n"
"uniform sampler2D _texMask;\n"
"void main() {\n"
"    vec4 texColor = texture2D(_tex, gl_TexCoord[0].st);\n"
"    float maskAlpha = texture2D(_texMask, gl_TexCoord[0].st).a;\n"
"    gl_FragColor = texColor * maskAlpha;\n"
"}\n";

static const char* shader_frag_gradient = "#version 120\n"
"#define LINEAR 0\n"
"#define RADIAL 1\n"
"#define CONIC 2\n"
"#define REPEATING_LINEAR 3\n"
"#define REPEATING_RADIAL 4\n"
"#define REPEATING_CONIC 5\n"
"#define PI 3.14159265358979323846\n"
"#define MAX_NUM_STOPS 16\n"
"\n"
"uniform int _func;\n"
"uniform vec2 _p;\n"
"uniform vec2 _v;\n"
"uniform vec4 _stop_colors[MAX_NUM_STOPS];\n"
"uniform float _stop_positions[MAX_NUM_STOPS];\n"
"uniform int _num_stops;\n"
"\n"
"vec4 mix_stop_colors(float t) {\n"
"    vec4 color = _stop_colors[0];\n"
"    for (int i = 1; i < MAX_NUM_STOPS; i++) {\n"
"        if (i >= _num_stops) break;\n"
"        float edge0 = _stop_positions[i - 1];\n"
"        float edge1 = _stop_positions[i];\n"
"        float factor = (edge1 > edge0) ? smoothstep(edge0, edge1, t) : step(edge1, t);\n"
"        color = mix(color, _stop_colors[i], factor);\n"
"    }\n"
"    return color;\n"
"}\n"
"\n"
"void main() {\n"
"    float t = 0.0;\n"
"    if (_func == LINEAR || _func == REPEATING_LINEAR) {\n"
"        float dist_square = dot(_v, _v);\n"
"        vec2 V = gl_TexCoord[0].st - _p;\n"
"        t = (dist_square > 0.000001) ? (dot(_v, V) / dist_square) : 0.0;\n"
"    } else if (_func == RADIAL || _func == REPEATING_RADIAL) {\n"
"        vec2 V = gl_TexCoord[0].st - _p;\n"
"        t = length(_v * V);\n"
"    } else if (_func == CONIC || _func == REPEATING_CONIC) {\n"
"        vec2 diff = gl_TexCoord[0].st - _p;\n"
"        vec2 V = vec2(_v.x * diff.x + _v.y * diff.y, -_v.y * diff.x + _v.x * diff.y);\n"
"        t = 0.5 + atan(-V.x, V.y) / (2.0 * PI);\n"
"    }\n"
"\n"
"    if (_func == REPEATING_LINEAR || _func == REPEATING_RADIAL || _func == REPEATING_CONIC) {\n"
"        float t0 = _stop_positions[0];\n"
"        float t1 = t0;\n"
"        for (int i = 1; i < MAX_NUM_STOPS; i++) {\n"
"            if (i < _num_stops) t1 = _stop_positions[i];\n"
"        }\n"
"        float span = t1 - t0;\n"
"        if (span > 0.000001) {\n"
"            t = t0 + mod(t - t0, span);\n"
"        }\n"
"    }\n"
"\n"
"    gl_FragColor = gl_Color * mix_stop_colors(t);\n"
"}\n";

static const char* shader_frag_creation = "#version 120\n"
"uniform float _value;\n"
"uniform vec2 _dimensions;\n"
"void main() {\n"
"    float t = _value;\n"
"    vec3 c = vec3(0.0);\n"
"    float l = 1.0;\n"
"    for (int i = 0; i < 3; i++) {\n"
"        vec2 p = gl_TexCoord[0].st;\n"
"        vec2 uv = p;\n"
"        p -= 0.5;\n"
"        p.x *= (_dimensions.y > 0.0 ? _dimensions.x / _dimensions.y : 1.0);\n"
"        float z = t + float(i) * 0.07;\n"
"        l = length(p);\n"
"        uv += p / (l > 0.0001 ? l : 0.0001) * (sin(z) + 1.0) * abs(sin(l * 9.0 - z - z));\n"
"        c[i] = 0.01 / length(mod(uv, 1.0) - 0.5);\n"
"    }\n"
"    gl_FragColor = vec4(c / (l > 0.0001 ? l : 0.0001), gl_Color.a);\n"
"}\n";

namespace Gfx {

enum class ProgramId { Passthrough, ColorMatrix, Blur, DropShadow, BlendMask, Gradient, Creation, Count };
enum class UniformId {
    Tex,
    ColorMatrix,
    TexelOffset,
    TexCoordMin,
    TexCoordMax,
    TexMask,
    Weights,
    Color,
    Func,
    P,
    V,
    StopColors,
    StopPositions,
    NumStops,
    Value,
    Dimensions,
    Count
};

static const char* const program_uniform_names[(size_t)UniformId::Count] = {
    "_tex", "_color_matrix", "_texelOffset", "_texCoordMin", "_texCoordMax", "_texMask", "_weights[0]", "_color",
    "_func", "_p", "_v", "_stop_colors[0]", "_stop_positions[0]", "_num_stops", "_value", "_dimensions"
};

struct ProgramData {
    GLuint programs[(size_t)ProgramId::Count] = {0};
    GLuint frag_shaders[(size_t)ProgramId::Count] = {0};
    GLint uniforms[(size_t)ProgramId::Count][(size_t)UniformId::Count];
    
    ProgramData() {
        for (int i=0; i<(int)ProgramId::Count; ++i)
            for (int j=0; j<(int)UniformId::Count; ++j)
                uniforms[i][j] = -1;
    }
};

struct FramebufferData {
    int width, height;
    GLuint framebuffer;
    GLuint color_tex_buffer;
    GLuint depth_stencil_buffer;
    bool owns_depth_stencil_buffer;
};

static void CheckGLError(const char* op) {
#ifdef RMLUI_DEBUG
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "OpenGL error during %s. Error code 0x%x.", op, err);
    }
#endif
}

static bool CreateFragmentProgram(ProgramData& data, ProgramId id, const char* code) {
    GLuint shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(shader, 1, &code, NULL);
    glCompileShader(shader);
    
    GLint status;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_FALSE) {
        char log_buf[512];
        GLsizei log_len = 0;
        glGetShaderInfoLog(shader, sizeof(log_buf), &log_len, log_buf);
        Rml::Log::Message(Rml::Log::LT_ERROR, "Shader compile failure: %s", log_buf);
        glDeleteShader(shader);
        return false;
    }
    
    GLuint prog = glCreateProgram();
    glAttachShader(prog, shader);
    glLinkProgram(prog);
    
    glGetProgramiv(prog, GL_LINK_STATUS, &status);
    if (status == GL_FALSE) {
        char log_buf[512];
        GLsizei log_len = 0;
        glGetProgramInfoLog(prog, sizeof(log_buf), &log_len, log_buf);
        Rml::Log::Message(Rml::Log::LT_ERROR, "Program link failure: %s", log_buf);
        glDeleteProgram(prog);
        glDeleteShader(shader);
        return false;
    }
    
    data.frag_shaders[(size_t)id] = shader;
    data.programs[(size_t)id] = prog;
    
    for (int i = 0; i < (int)UniformId::Count; i++) {
        GLint loc = glGetUniformLocation(prog, program_uniform_names[i]);
        if (loc == -1) {
            const char* base_name = program_uniform_names[i];
            size_t len = strlen(base_name);
            if (len > 3 && strcmp(base_name + len - 3, "[0]") == 0) {
                std::string clean_name(base_name, len - 3);
                loc = glGetUniformLocation(prog, clean_name.c_str());
            }
        }
        data.uniforms[(size_t)id][i] = loc;
    }
    return true;
}

static bool CreateShaders(ProgramData& data) {
    CreateFragmentProgram(data, ProgramId::Passthrough, shader_frag_passthrough);
    CreateFragmentProgram(data, ProgramId::ColorMatrix, shader_frag_color_matrix);
    CreateFragmentProgram(data, ProgramId::Blur, shader_frag_blur);
    CreateFragmentProgram(data, ProgramId::DropShadow, shader_frag_drop_shadow);
    CreateFragmentProgram(data, ProgramId::BlendMask, shader_frag_blend_mask);
    CreateFragmentProgram(data, ProgramId::Gradient, shader_frag_gradient);
    CreateFragmentProgram(data, ProgramId::Creation, shader_frag_creation);
    
    glUseProgram(data.programs[(size_t)ProgramId::BlendMask]);
    if(data.uniforms[(size_t)ProgramId::BlendMask][(size_t)UniformId::TexMask] != -1)
        glUniform1i(data.uniforms[(size_t)ProgramId::BlendMask][(size_t)UniformId::TexMask], 1);
    glUseProgram(0);
    return true;
}

static void DestroyShaders(ProgramData& data) {
    for (int i=0; i<(int)ProgramId::Count; i++) {
        if (data.programs[i]) glDeleteProgram(data.programs[i]);
        if (data.frag_shaders[i]) glDeleteShader(data.frag_shaders[i]);
    }
}

static bool CreateFramebuffer(FramebufferData& out_fb, int width, int height, GLuint shared_depth) {
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

    GLuint color_tex = 0;
    glGenTextures(1, &color_tex);
    glBindTexture(GL_TEXTURE_2D, color_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_tex, 0);

    GLuint depth_stencil = 0;
    if (shared_depth) {
        depth_stencil = shared_depth;
    } else {
        glGenRenderbuffers(1, &depth_stencil);
        glBindRenderbuffer(GL_RENDERBUFFER, depth_stencil);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    }
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth_stencil);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Framebuffer incomplete");
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    
    out_fb.width = width;
    out_fb.height = height;
    out_fb.framebuffer = framebuffer;
    out_fb.color_tex_buffer = color_tex;
    out_fb.depth_stencil_buffer = depth_stencil;
    out_fb.owns_depth_stencil_buffer = !shared_depth;
    return true;
}

static void DestroyFramebuffer(FramebufferData& fb) {
    if (fb.framebuffer) glDeleteFramebuffers(1, &fb.framebuffer);
    if (fb.color_tex_buffer) glDeleteTextures(1, &fb.color_tex_buffer);
    if (fb.owns_depth_stencil_buffer && fb.depth_stencil_buffer) glDeleteRenderbuffers(1, &fb.depth_stencil_buffer);
    fb = {};
}

} // namespace Gfx

// --- RenderLayerStack ---
class RenderLayerStack {
public:
    RenderLayerStack() {}
    ~RenderLayerStack() { DestroyFramebuffers(); }

    Rml::LayerHandle PushLayer() {
        if (layers_size == (int)fb_layers.size()) {
            Gfx::FramebufferData fb = {};
            GLuint shared_depth = fb_layers.empty() ? 0 : fb_layers.front().depth_stencil_buffer;
            Gfx::CreateFramebuffer(fb, width, height, shared_depth);
            fb_layers.push_back(fb);
        }
        layers_size++;
        return GetTopLayerHandle();
    }
    void PopLayer() {
        RMLUI_ASSERT(layers_size > 0);
        layers_size--;
    }
    GLuint base_framebuffer = 0;
    
    const Gfx::FramebufferData& GetLayer(Rml::LayerHandle layer) const {
        if (layer == 0) {
            static Gfx::FramebufferData backbuffer = {};
            backbuffer.framebuffer = base_framebuffer;
            backbuffer.width = width;
            backbuffer.height = height;
            backbuffer.color_tex_buffer = 0;
            return backbuffer;
        }
        return fb_layers[(size_t)layer - 1];
    }
    const Gfx::FramebufferData& GetTopLayer() const {
        return GetLayer(GetTopLayerHandle());
    }
    Rml::LayerHandle GetTopLayerHandle() const {
        return static_cast<Rml::LayerHandle>(layers_size);
    }
    const Gfx::FramebufferData& GetPostprocessPrimary() { return EnsureFramebufferPostprocess(0); }
    const Gfx::FramebufferData& GetPostprocessSecondary() { return EnsureFramebufferPostprocess(1); }
    const Gfx::FramebufferData& GetPostprocessTertiary() { return EnsureFramebufferPostprocess(2); }
    const Gfx::FramebufferData& GetBlendMask() { return EnsureFramebufferPostprocess(3); }

    void SwapPostprocessPrimarySecondary() {
        std::swap(fb_postprocess[0], fb_postprocess[1]);
    }
    void BeginFrame(int new_width, int new_height) {
        RMLUI_ASSERT(layers_size == 0);
        GLint current_fb = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &current_fb);
        base_framebuffer = (GLuint)current_fb;
        
        if (new_width != width || new_height != height) {
            width = new_width;
            height = new_height;
            DestroyFramebuffers();
        }
    }
    void EndFrame() {
        RMLUI_ASSERT(layers_size == 0);
        if (fb_layers.size() > 2) {
            for (size_t i = 2; i < fb_layers.size(); i++)
                Gfx::DestroyFramebuffer(fb_layers[i]);
            fb_layers.resize(2);
        }
    }
private:
    void DestroyFramebuffers() {
        for (auto& fb : fb_layers) Gfx::DestroyFramebuffer(fb);
        for (auto& fb : fb_postprocess) Gfx::DestroyFramebuffer(fb);
        fb_layers.clear();
        fb_postprocess.clear();
        layers_size = 0;
    }
    const Gfx::FramebufferData& EnsureFramebufferPostprocess(int index) {
        while ((int)fb_postprocess.size() <= index) {
            Gfx::FramebufferData fb = {};
            Gfx::CreateFramebuffer(fb, width, height, 0);
            fb_postprocess.push_back(fb);
        }
        return fb_postprocess[index];
    }

    int width = 0, height = 0;
    int layers_size = 0;
    Rml::Vector<Gfx::FramebufferData> fb_layers;
    Rml::Vector<Gfx::FramebufferData> fb_postprocess;
};


// --- Filters Implementation ---
enum class FilterType { Invalid = 0, Passthrough, Blur, DropShadow, ColorMatrix, MaskImage };
struct CompiledFilter {
    FilterType type;
    float blend_factor;
    float sigma;
    Rml::Vector2f offset;
    Rml::ColourbPremultiplied color;
    Rml::Matrix4f color_matrix;
};


// --- RocketRender Base Functions ---
void SaveGLState()
{
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
}
void RestoreGLState()
{
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopClientAttrib();

    glPopAttrib();
}

RocketRender RocketRender::m_Instance;

RocketRender::RocketRender() {
}
RocketRender::~RocketRender() {
    if (program_data) Gfx::DestroyShaders(*program_data);
}

struct SteamAvatarEntry
{
    GLuint textureId = 0;
    int width = 0;
    int height = 0;
    bool isDefault = true;
};
static std::map<uint64, SteamAvatarEntry> s_steamAvatarCache;

static void UpdatePendingSteamAvatars()
{
	ISteamFriends *pFriends = RocketUI_SteamFriends();
	ISteamUtils *pUtils = RocketUI_SteamUtils();
	if (!pFriends || !pUtils)
		return;

	for (std::map<uint64, SteamAvatarEntry>::iterator it = s_steamAvatarCache.begin(); it != s_steamAvatarCache.end(); ++it)
	{
		if (it->second.isDefault && it->first != 0)
		{
			CSteamID steamID(it->first);
			int iAvatar = pFriends->GetMediumFriendAvatar(steamID);
			if (iAvatar > 0)
			{
				uint32 wide = 0, tall = 0;
				if (pUtils->GetImageSize(iAvatar, &wide, &tall) && wide > 0 && tall > 0)
				{
					int bufSize = wide * tall * 4;
					unsigned char *rgbDest = new unsigned char[bufSize];
					if (pUtils->GetImageRGBA(iAvatar, rgbDest, bufSize))
					{
                        glBindTexture(GL_TEXTURE_2D, it->second.textureId);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, wide, tall, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbDest);
                        it->second.width = wide;
                        it->second.height = tall;
                        it->second.isDefault = false;
                    }
                    delete[] rgbDest;
                }
            }
        }
    }
}

bool RocketRender::EnsureGL()
{
    if (m_bGLReady)
        return true;

    GLADloadproc loader = nullptr;
    if (GetSDL() && GetSDL()->IsGood() && GetSDL()->GL_GetProcAddress)
        loader = reinterpret_cast<GLADloadproc>(GetSDL()->GL_GetProcAddress);

#if defined(_WIN32)
    m_bGLReady = loader ? gladLoadGLLoader(loader) : gladLoadGL();
#else
    m_bGLReady = loader && gladLoadGLLoader(loader);
#endif

    if (!m_bGLReady)
        Warning("[RocketUI] glad: failed to load OpenGL\n");
    else if (!GLAD_GL_VERSION_2_0)
    {
        Warning("[RocketUI] OpenGL 2.0 is not available, disabling RocketUI rendering\n");
        m_bGLReady = false;
    }

    return m_bGLReady;
}

void RocketRender::PrepareGLState()
{
    if (!EnsureGL())
        return;

    if (!program_data) {
        program_data = Rml::MakeUnique<Gfx::ProgramData>();
        Gfx::CreateShaders(*program_data);
    }
    if (!render_layers) {
        render_layers = Rml::MakeUnique<RenderLayerStack>();
    }
    render_layers->BeginFrame(m_width, m_height);

    UpdatePendingSteamAvatars();

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, m_width, m_height, 0, -10000, 10000);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glDisable(GL_CULL_FACE);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    for (int i=0; i<16; i++) glDisableVertexAttribArray(i);

    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);

    glViewport(0, 0, m_width, m_height);
    glDisable(GL_SCISSOR_TEST);
    scissor_state = Rml::Rectanglei::MakeInvalid();

    glEnable(GL_BLEND);
    glBlendColor(1, 1, 1, 1);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBlendEquation(GL_FUNC_ADD);
}

void RocketRender::EndFrame() {
    if (render_layers) render_layers->EndFrame();
}

struct geometryObjs {
    GLuint vbo;   
    GLuint ibo;   
    int num_indices;
    const GLint* renderable;
};

void RocketRender::RenderGeometry(Rml::CompiledGeometryHandle handle, Rml::Vector2f translation, Rml::TextureHandle texture)
{
    geometryObjs* geometry = (geometryObjs*)handle;

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glTranslatef(translation.x, translation.y, 0);

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);

    glBindBuffer(GL_ARRAY_BUFFER, geometry->vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geometry->ibo);

    glVertexPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, position));
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, colour));

	    if (!texture || texture == (Rml::TextureHandle)-2)
    {
		glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	}
	else
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, (GLuint) texture);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, tex_coord));
    }
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDrawElements(GL_TRIANGLES, geometry->num_indices, GL_UNSIGNED_INT, (const GLvoid*)0);
    
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glPopMatrix();
}


Rml::CompiledGeometryHandle RocketRender::CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices)
{
    geometryObjs *gobjs = new geometryObjs();
    gobjs->num_indices = indices.size();
    glGenBuffers(1, &gobjs->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gobjs->vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Rml::Vertex), vertices.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &gobjs->ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gobjs->ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(int), indices.data(), GL_STATIC_DRAW);
    gobjs->renderable = indices.data();

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    return (Rml::CompiledGeometryHandle)gobjs;
}

void RocketRender::EnableScissorRegion(bool enable)
{
    if (enable)
    {
        glEnable(GL_SCISSOR_TEST);
    }
    else
    {
        glDisable(GL_SCISSOR_TEST);
        scissor_state = Rml::Rectanglei::MakeInvalid();
    }
}

void RocketRender::SetScissor(Rml::Rectanglei region, bool vertically_flip)
{
    int y = m_height - (region.Position().y + region.Size().y);
    glScissor(region.Position().x, y, region.Size().x, region.Size().y);
}

void RocketRender::SetScissorRegion(Rml::Rectanglei region)
{
    scissor_state = region;
    SetScissor(region, true);
}

namespace
{
// Texture creation can happen during layout/update, outside the Rml render
// pass. Restore the previously bound texture so we don't disturb whatever the
// engine or VGUI left bound.
struct TextureBindingGuard
{
    GLint previous = 0;

    TextureBindingGuard()
    {
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    }

    ~TextureBindingGuard()
    {
        glBindTexture(GL_TEXTURE_2D, (GLuint)previous);
    }
};

// RmlUi feeds the renderer premultiplied colours and blends with
// glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA). Image files and the Steam
// avatar API give us straight alpha, so premultiply before uploading.
// Font atlases and SVG textures are already premultiplied by RmlUi and must
// not go through this.
void PremultiplyAlpha(unsigned char* pixels, int width, int height)
{
    const size_t count = (size_t)width * (size_t)height;
    for (size_t i = 0; i < count; ++i)
    {
        unsigned char* p = pixels + i * 4;
        const unsigned int alpha = p[3];
        if (alpha == 255)
            continue;

        p[0] = (unsigned char)((p[0] * alpha + 127) / 255);
        p[1] = (unsigned char)((p[1] * alpha + 127) / 255);
        p[2] = (unsigned char)((p[2] * alpha + 127) / 255);
    }
}
} // namespace

static Rml::TextureHandle LoadSteamAvatar(Rml::Vector2i& texture_dimensions, const Rml::String& source)
{
    TextureBindingGuard binding_guard;

    uint64 steamID64 = 0;
    if (source.size() > 14)
    {
        steamID64 = (uint64)strtoull(source.c_str() + 14, NULL, 10);
    }

    std::map<uint64, SteamAvatarEntry>::iterator it = s_steamAvatarCache.find(steamID64);
    if (it != s_steamAvatarCache.end() && !it->second.isDefault && it->second.textureId != 0)
    {
        texture_dimensions.x = it->second.width;
        texture_dimensions.y = it->second.height;
        return (Rml::TextureHandle)it->second.textureId;
    }

    int iAvatar = 0;
    ISteamFriends *pFriends = RocketUI_SteamFriends();
    ISteamUtils *pUtils = RocketUI_SteamUtils();
    if (steamID64 != 0 && pFriends && pUtils)
    {
        CSteamID steamID(steamID64);
        iAvatar = pFriends->GetMediumFriendAvatar(steamID);
        if (iAvatar <= 0)
        {
            pFriends->RequestUserInformation(steamID, false);
        }
    }

    if (iAvatar > 0)
    {
        uint32 wide = 0, tall = 0;
        if (pUtils->GetImageSize(iAvatar, &wide, &tall) && wide > 0 && tall > 0)
        {
            int bufSize = wide * tall * 4;
            unsigned char *rgbDest = new unsigned char[bufSize];
            if (pUtils->GetImageRGBA(iAvatar, rgbDest, bufSize))
            {
                PremultiplyAlpha(rgbDest, (int)wide, (int)tall);

                GLuint texId = (it != s_steamAvatarCache.end()) ? it->second.textureId : 0;
                if (texId == 0)
                {
                    glGenTextures(1, &texId);
                }
                glBindTexture(GL_TEXTURE_2D, texId);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, wide, tall, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbDest);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

                SteamAvatarEntry &entry = s_steamAvatarCache[steamID64];
                entry.textureId = texId;
                entry.width = wide;
                entry.height = tall;
                entry.isDefault = false;

                texture_dimensions.x = wide;
                texture_dimensions.y = tall;

                delete[] rgbDest;
                return (Rml::TextureHandle)texId;
            }
            delete[] rgbDest;
        }
    }

    if (it != s_steamAvatarCache.end() && it->second.textureId != 0)
    {
        texture_dimensions.x = it->second.width;
        texture_dimensions.y = it->second.height;
        return (Rml::TextureHandle)it->second.textureId;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    const int defSize = 32;
    unsigned char defaultRgba[defSize * defSize * 4];
    for (int y = 0; y < defSize; y++)
    {
        for (int x = 0; x < defSize; x++)
        {
            int idx = (y * defSize + x) * 4;
            bool isHead = ((x - 16) * (x - 16) + (y - 11) * (y - 11) <= 25);
            bool isBody = (y >= 19 && y <= 30 && (x >= 7 && x <= 25) && ((x - 16) * (x - 16) + (y - 25) * (y - 25) <= 100));
            unsigned char bg = 38;
            unsigned char fg = 120;
            unsigned char c = (isHead || isBody) ? fg : bg;
            defaultRgba[idx + 0] = c;
            defaultRgba[idx + 1] = c;
            defaultRgba[idx + 2] = c;
            defaultRgba[idx + 3] = 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, defSize, defSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, defaultRgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    SteamAvatarEntry &entry = s_steamAvatarCache[steamID64];
    entry.textureId = texId;
    entry.width = defSize;
    entry.height = defSize;
    entry.isDefault = true;

    texture_dimensions.x = defSize;
    texture_dimensions.y = defSize;
    return (Rml::TextureHandle)texId;
}

static void ResolveSprayColor(const char* name, unsigned char& r, unsigned char& g, unsigned char& b)
{
    struct SprayColor { const char* name; unsigned char r, g, b; };
    static const SprayColor kColors[] = {
        { "Orange", 255, 120, 24 },
        { "Yellow", 225, 180, 24 },
        { "Blue",   0,   60,  255 },
        { "Ltblue", 0,   167, 255 },
        { "Green",  0,   167, 0 },
        { "Red",    255, 43,  0 },
        { "Brown",  123, 73,  0 },
        { "Ltgray", 100, 100, 100 },
        { "Dkgray", 36,  36,  36 },
    };

    if (name && name[0])
    {
        for (size_t i = 0; i < sizeof(kColors) / sizeof(kColors[0]); ++i)
        {
            if (V_stricmp(name, kColors[i].name) == 0)
            {
                r = kColors[i].r;
                g = kColors[i].g;
                b = kColors[i].b;
                return;
            }
        }
    }

    r = 255;
    g = 120;
    b = 24;
}

static Rml::TextureHandle LoadSprayTexture(RocketRender& renderer, Rml::Vector2i& texture_dimensions, const Rml::String& source)
{
    if (!g_pFullFileSystem)
        return 0;

    // URI format: spray://<color>/<logo_name>
    const Rml::String rest = source.substr(8);
    const size_t slash = rest.find('/');
    if (slash == Rml::String::npos)
        return 0;

    const Rml::String color_name = rest.substr(0, slash);
    const Rml::String logo_name = rest.substr(slash + 1);
    if (logo_name.empty() ||
        logo_name.find("..") != Rml::String::npos ||
        logo_name.find('/') != Rml::String::npos ||
        logo_name.find('\\') != Rml::String::npos)
    {
        return 0;
    }

    const Rml::String path = "logos/" + logo_name + ".bmp";
    FileHandle_t file = g_pFullFileSystem->Open(path.c_str(), "rb", "GAME");
    if (file == FILESYSTEM_INVALID_HANDLE)
        return 0;

    const int file_size = g_pFullFileSystem->Size(file);
    if (file_size <= 0)
    {
        g_pFullFileSystem->Close(file);
        return 0;
    }

    std::vector<unsigned char> buffer((size_t)file_size);
    const int bytes_read = g_pFullFileSystem->Read(buffer.data(), file_size, file);
    g_pFullFileSystem->Close(file);
    if (bytes_read != file_size)
        return 0;

    int width = 0, height = 0, channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(buffer.data(), file_size, &width, &height, &channels, 4);
    if (!pixels || width <= 0 || height <= 0)
    {
        if (pixels)
            stbi_image_free(pixels);
        return 0;
    }

    const size_t count = (size_t)width * (size_t)height;
    bool monochrome = true;
    for (size_t i = 0; i < count; ++i)
    {
        const unsigned char* p = pixels + i * 4;
        const unsigned char mx = std::max(p[0], std::max(p[1], p[2]));
        const unsigned char mn = std::min(p[0], std::min(p[1], p[2]));
        if (mx - mn > 4)
        {
            monochrome = false;
            break;
        }
    }

    unsigned char cr = 255, cg = 120, cb = 24;
    if (monochrome)
        ResolveSprayColor(color_name.c_str(), cr, cg, cb);

    for (size_t i = 0; i < count; ++i)
    {
        unsigned char* p = pixels + i * 4;
        const unsigned char intensity = std::max(p[0], std::max(p[1], p[2]));
        if (monochrome)
        {
            p[0] = cr;
            p[1] = cg;
            p[2] = cb;
            p[3] = intensity;
        }
        else
        {
            if (intensity <= 8)
                p[3] = 0;
            else if (intensity < 24)
                p[3] = (unsigned char)(((intensity - 8) * 255) / 16);
            else
                p[3] = 255;
        }
    }

    texture_dimensions.x = width;
    texture_dimensions.y = height;

    PremultiplyAlpha(pixels, width, height);

    Rml::TextureHandle result = renderer.GenerateTexture(
        Rml::Span<const Rml::byte>(pixels, count * 4), texture_dimensions);

    stbi_image_free(pixels);
    return result;
}

Rml::TextureHandle RocketRender::LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source)
{
    if (!EnsureGL())
    {
        Rml::Log::Message(Rml::Log::LT_WARNING, "[RocketUI] Cannot load texture '%s': OpenGL is not ready", source.c_str());
        return 0;
    }

    if (source.rfind("steamavatar://", 0) == 0)
    {
        return LoadSteamAvatar(texture_dimensions, source);
    }

    if (source.rfind("spray://", 0) == 0)
    {
        return LoadSprayTexture(*this, texture_dimensions, source);
    }

    Rml::FileInterface* file_interface = Rml::GetFileInterface();
    if (!file_interface)
        return 0;

    Rml::FileHandle file_handle = file_interface->Open(source);
    if (!file_handle)
    {
        Rml::Log::Message(Rml::Log::LT_WARNING, "[RocketUI] Could not open texture '%s'", source.c_str());
        return 0;
    }

    file_interface->Seek(file_handle, 0, SEEK_END);
    size_t buffer_size = file_interface->Tell(file_handle);
    file_interface->Seek(file_handle, 0, SEEK_SET);

    if (buffer_size == 0)
    {
        file_interface->Close(file_handle);
        return 0;
    }

    std::vector<unsigned char> buffer(buffer_size);
    size_t bytes_read = file_interface->Read(buffer.data(), buffer_size, file_handle);
    file_interface->Close(file_handle);

    if (bytes_read != buffer_size)
    {
        Rml::Log::Message(Rml::Log::LT_WARNING, "[RocketUI] Short read while loading texture '%s'", source.c_str());
        return 0;
    }

    // Always decode into tightly packed RGBA. stb_image's default row order
    // (top-to-bottom, no extra flip) matches the previous TGA loader.
    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(buffer.data(), (int)buffer_size, &width, &height, &channels, 4);
    if (!pixels)
    {
        const char* reason = stbi_failure_reason();
        Rml::Log::Message(Rml::Log::LT_WARNING, "[RocketUI] Could not decode texture '%s': %s",
            source.c_str(), reason ? reason : "unknown error");
        return 0;
    }

    texture_dimensions.x = width;
    texture_dimensions.y = height;

    PremultiplyAlpha(pixels, width, height);

    Rml::TextureHandle result = GenerateTexture(
        Rml::Span<const Rml::byte>(pixels, (size_t)width * (size_t)height * 4), texture_dimensions);

    stbi_image_free(pixels);
    return result;
}

Rml::TextureHandle RocketRender::GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i source_dimensions)
{
    if (!EnsureGL())
        return 0;

    TextureBindingGuard binding_guard;

    GLuint texture_id = 0;
    glGenTextures(1, &texture_id);
    if (texture_id == 0) return false;

    glBindTexture(GL_TEXTURE_2D, texture_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, source_dimensions.x, source_dimensions.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, source.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return (Rml::TextureHandle)texture_id;
}

void RocketRender::ReleaseTexture(Rml::TextureHandle texture)
{
    if (!texture || !EnsureGL())
        return;

    for (std::map<uint64, SteamAvatarEntry>::iterator it = s_steamAvatarCache.begin(); it != s_steamAvatarCache.end(); ++it)
    {
        if (it->second.textureId == (GLuint)texture)
        {
            s_steamAvatarCache.erase(it);
            break;
        }
    }
    glDeleteTextures(1, (GLuint*) &texture);
}
void RocketRender::ReleaseGeometry(Rml::CompiledGeometryHandle handle) {
    geometryObjs* geometry = (geometryObjs*)handle;
    glDeleteBuffers(1, &geometry->vbo);
    glDeleteBuffers(1, &geometry->ibo);
    delete geometry;
}

void RocketRender::SetTransform(const Rml::Matrix4f *trans)
{
    m_transformEnabled = (bool)trans;
    glMatrixMode(GL_MODELVIEW);
    if (trans) {
        transform = *trans;
        if (std::is_same<Rml::Matrix4f, Rml::ColumnMajorMatrix4f>::value)
            glLoadMatrixf(trans->data());
        else if (std::is_same<Rml::Matrix4f, Rml::RowMajorMatrix4f>::value)
            glLoadMatrixf(trans->Transpose().data());
    } else {
        glLoadIdentity();
    }
}

// --- Layers & Filters Impl ---

Rml::LayerHandle RocketRender::PushLayer() {
    if(!render_layers) return 0;
    Rml::LayerHandle layer = render_layers->PushLayer();
    const Gfx::FramebufferData& fb = render_layers->GetLayer(layer);
    glBindFramebuffer(GL_FRAMEBUFFER, fb.framebuffer);
    
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    
    SetScissor(scissor_state, false); // FBO is not flipped
    return layer;
}

void RocketRender::CompositeLayers(Rml::LayerHandle source, Rml::LayerHandle destination, Rml::BlendMode blend_mode,
    Rml::Span<const Rml::CompiledFilterHandle> filters)
{
    if(!render_layers) return;
    BlitLayerToPostprocessPrimary(source);
    RenderFilters(filters);
    
    GLuint dest_fb = render_layers->GetLayer(destination).framebuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, dest_fb);
    SetScissor(scissor_state, destination == 0);
    
    glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::Passthrough]);
    glBlendFunc(GL_ONE, blend_mode == Rml::BlendMode::Replace ? GL_ZERO : GL_ONE_MINUS_SRC_ALPHA);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessPrimary().color_tex_buffer);
    DrawFullscreenQuad();
    
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    
    glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    
    if (destination != render_layers->GetTopLayerHandle()) {
        glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetTopLayer().framebuffer);
    }
}

void RocketRender::PopLayer() {
    if(!render_layers) return;
    render_layers->PopLayer();
    GLuint fb = render_layers->GetTopLayer().framebuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    SetScissor(scissor_state, false);
}

Rml::TextureHandle RocketRender::SaveLayerAsTexture() {
    if(!render_layers) return 0;
    const Gfx::FramebufferData& fb = render_layers->GetTopLayer();
    
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, fb.width, fb.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb.framebuffer);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, fb.width, fb.height);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    
    return (Rml::TextureHandle)tex;
}

Rml::CompiledFilterHandle RocketRender::SaveLayerAsMaskImage() {
    if(!render_layers) return 0;
    Rml::TextureHandle tex = SaveLayerAsTexture();
    if (!tex) return 0;
    
    CompiledFilter filter = {};
    filter.type = FilterType::MaskImage;
    return reinterpret_cast<Rml::CompiledFilterHandle>(new CompiledFilter(std::move(filter)));
}

Rml::CompiledFilterHandle RocketRender::CompileFilter(const Rml::String& name, const Rml::Dictionary& parameters) {
    CompiledFilter filter = {};
    if (name == "opacity") {
        filter.type = FilterType::Passthrough;
        filter.blend_factor = Rml::Get(parameters, "value", 1.0f);
    } else if (name == "blur") {
        filter.type = FilterType::Blur;
        filter.sigma = Rml::Get(parameters, "sigma", 1.0f);
    } else if (name == "drop-shadow") {
        filter.type = FilterType::DropShadow;
        filter.sigma = Rml::Get(parameters, "sigma", 0.f);
        filter.color = Rml::Get(parameters, "color", Rml::Colourb()).ToPremultiplied();
        filter.offset = Rml::Get(parameters, "offset", Rml::Vector2f(0.f));
    } else if (name == "brightness") {
        filter.type = FilterType::ColorMatrix;
        float value = Rml::Get(parameters, "value", 1.0f);
        filter.color_matrix = Rml::Matrix4f::Diag(value, value, value, 1.f);
    } else if (name == "contrast") {
        filter.type = FilterType::ColorMatrix;
        const float value = Rml::Get(parameters, "value", 1.0f);
        const float grayness = 0.5f - 0.5f * value;
        filter.color_matrix = Rml::Matrix4f::Diag(value, value, value, 1.f);
        filter.color_matrix.SetColumn(3, Rml::Vector4f(grayness, grayness, grayness, 1.f));
    } else if (name == "invert") {
        filter.type = FilterType::ColorMatrix;
        const float value = Rml::Math::Clamp(Rml::Get(parameters, "value", 1.0f), 0.f, 1.f);
        const float inverted = 1.f - 2.f * value;
        filter.color_matrix = Rml::Matrix4f::Diag(inverted, inverted, inverted, 1.f);
        filter.color_matrix.SetColumn(3, Rml::Vector4f(value, value, value, 1.f));
    } else if (name == "grayscale") {
        filter.type = FilterType::ColorMatrix;
        const float value = Rml::Get(parameters, "value", 1.0f);
        const float rev_value = 1.f - value;
        const Rml::Vector3f gray = value * Rml::Vector3f(0.2126f, 0.7152f, 0.0722f);
        filter.color_matrix = Rml::Matrix4f::FromRows(
            {gray.x + rev_value, gray.y,             gray.z,             0.f},
            {gray.x,             gray.y + rev_value, gray.z,             0.f},
            {gray.x,             gray.y,             gray.z + rev_value, 0.f},
            {0.f,                0.f,                0.f,                1.f}
        );
    }

    if (filter.type != FilterType::Invalid)
        return reinterpret_cast<Rml::CompiledFilterHandle>(new CompiledFilter(std::move(filter)));
    return 0;
}

void RocketRender::ReleaseFilter(Rml::CompiledFilterHandle filter) {
    delete reinterpret_cast<CompiledFilter*>(filter);
}

enum class CompiledShaderType {
    Invalid = 0,
    Gradient,
    Creation
};

enum class ShaderGradientFunction {
    Linear = 0,
    Radial = 1,
    Conic = 2,
    RepeatingLinear = 3,
    RepeatingRadial = 4,
    RepeatingConic = 5
};

struct CompiledShader {
    CompiledShaderType type;
    ShaderGradientFunction gradient_function;
    Rml::Vector2f p;
    Rml::Vector2f v;
    float stop_positions[16];
    float stop_colors[16 * 4];
    int num_stops;
    Rml::Vector2f dimensions;
};

static void ApplyColorStopList(CompiledShader& shader, const Rml::Dictionary& shader_parameters)
{
    Rml::Dictionary::const_iterator it = shader_parameters.find("color_stop_list");
    if (it == shader_parameters.end() || it->second.GetType() != Rml::Variant::COLORSTOPLIST)
        return;

    const Rml::ColorStopList& color_stop_list = it->second.GetReference<Rml::ColorStopList>();
    const int num_stops = (color_stop_list.size() < 16) ? (int)color_stop_list.size() : 16;
    shader.num_stops = num_stops;

    for (int i = 0; i < num_stops; i++)
    {
        const Rml::ColorStop& stop = color_stop_list[i];
        shader.stop_positions[i] = stop.position.number;
        shader.stop_colors[i * 4 + 0] = stop.color.red / 255.0f;
        shader.stop_colors[i * 4 + 1] = stop.color.green / 255.0f;
        shader.stop_colors[i * 4 + 2] = stop.color.blue / 255.0f;
        shader.stop_colors[i * 4 + 3] = stop.color.alpha / 255.0f;
    }
}

Rml::CompiledShaderHandle RocketRender::CompileShader(const Rml::String& name, const Rml::Dictionary& parameters)
{
    CompiledShader shader;
    memset(&shader, 0, sizeof(shader));

    if (name == "linear-gradient" || name == "repeating-linear-gradient")
    {
        shader.type = CompiledShaderType::Gradient;
        const bool repeating = Rml::Get(parameters, "repeating", false) || (name == "repeating-linear-gradient");
        shader.gradient_function = (repeating ? ShaderGradientFunction::RepeatingLinear : ShaderGradientFunction::Linear);
        shader.p = Rml::Get(parameters, "p0", Rml::Vector2f(0.f));
        shader.v = Rml::Get(parameters, "p1", Rml::Vector2f(0.f)) - shader.p;
        ApplyColorStopList(shader, parameters);
    }
    else if (name == "radial-gradient" || name == "repeating-radial-gradient")
    {
        shader.type = CompiledShaderType::Gradient;
        const bool repeating = Rml::Get(parameters, "repeating", false) || (name == "repeating-radial-gradient");
        shader.gradient_function = (repeating ? ShaderGradientFunction::RepeatingRadial : ShaderGradientFunction::Radial);
        shader.p = Rml::Get(parameters, "center", Rml::Vector2f(0.f));
        Rml::Vector2f radius = Rml::Get(parameters, "radius", Rml::Vector2f(1.f));
        shader.v = Rml::Vector2f(1.f / (radius.x != 0.f ? radius.x : 1.f), 1.f / (radius.y != 0.f ? radius.y : 1.f));
        ApplyColorStopList(shader, parameters);
    }
    else if (name == "conic-gradient" || name == "repeating-conic-gradient")
    {
        shader.type = CompiledShaderType::Gradient;
        const bool repeating = Rml::Get(parameters, "repeating", false) || (name == "repeating-conic-gradient");
        shader.gradient_function = (repeating ? ShaderGradientFunction::RepeatingConic : ShaderGradientFunction::Conic);
        shader.p = Rml::Get(parameters, "center", Rml::Vector2f(0.f));
        const float angle = Rml::Get(parameters, "angle", 0.f);
        shader.v = Rml::Vector2f(cosf(angle), sinf(angle));
        ApplyColorStopList(shader, parameters);
    }
    else if (name == "shader")
    {
        const Rml::String value = Rml::Get(parameters, "value", Rml::String());
        if (value == "creation")
        {
            shader.type = CompiledShaderType::Creation;
            shader.dimensions = Rml::Get(parameters, "dimensions", Rml::Vector2f(0.f));
        }
    }

    if (shader.type != CompiledShaderType::Invalid)
    {
        CompiledShader* pShader = new CompiledShader(shader);
        return reinterpret_cast<Rml::CompiledShaderHandle>(pShader);
    }

    Rml::Log::Message(Rml::Log::LT_WARNING, "Unsupported shader type '%s'.", name.c_str());
    return 0;
}

void RocketRender::ReleaseShader(Rml::CompiledShaderHandle effect_handle)
{
    delete reinterpret_cast<CompiledShader*>(effect_handle);
}

void RocketRender::RenderShader(Rml::CompiledShaderHandle shader_handle, Rml::CompiledGeometryHandle geometry_handle, Rml::Vector2f translation, Rml::TextureHandle texture)
{
    if (!shader_handle || !geometry_handle)
        return;

    if (!program_data) {
        program_data = Rml::MakeUnique<Gfx::ProgramData>();
        Gfx::CreateShaders(*program_data);
    }

    const CompiledShader& shader = *reinterpret_cast<const CompiledShader*>(shader_handle);
    geometryObjs* geometry = (geometryObjs*)geometry_handle;

    if (shader.type == CompiledShaderType::Gradient)
    {
        GLuint prog = program_data->programs[(size_t)Gfx::ProgramId::Gradient];
        if (!prog)
            return;

        glUseProgram(prog);

        GLint loc_func = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::Func];
        GLint loc_p = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::P];
        GLint loc_v = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::V];
        GLint loc_num_stops = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::NumStops];
        GLint loc_stop_positions = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::StopPositions];
        GLint loc_stop_colors = program_data->uniforms[(size_t)Gfx::ProgramId::Gradient][(size_t)Gfx::UniformId::StopColors];

        if (loc_func != -1) glUniform1i(loc_func, (int)shader.gradient_function);
        if (loc_p != -1) glUniform2f(loc_p, shader.p.x, shader.p.y);
        if (loc_v != -1) glUniform2f(loc_v, shader.v.x, shader.v.y);
        if (loc_num_stops != -1) glUniform1i(loc_num_stops, shader.num_stops);
        if (loc_stop_positions != -1) glUniform1fv(loc_stop_positions, shader.num_stops, shader.stop_positions);
        if (loc_stop_colors != -1) glUniform4fv(loc_stop_colors, shader.num_stops, shader.stop_colors);

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glTranslatef(translation.x, translation.y, 0);

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY);

        glBindBuffer(GL_ARRAY_BUFFER, geometry->vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geometry->ibo);

        glVertexPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, position));
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, colour));
        glTexCoordPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, tex_coord));

        glDisable(GL_TEXTURE_2D);

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        glDrawElements(GL_TRIANGLES, geometry->num_indices, GL_UNSIGNED_INT, (const GLvoid*)0);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

        glDisableClientState(GL_TEXTURE_COORD_ARRAY);

        glPopMatrix();

        glUseProgram(0);
    }
    else if (shader.type == CompiledShaderType::Creation)
    {
        GLuint prog = program_data->programs[(size_t)Gfx::ProgramId::Creation];
        if (!prog)
            return;

        glUseProgram(prog);

        GLint loc_value = program_data->uniforms[(size_t)Gfx::ProgramId::Creation][(size_t)Gfx::UniformId::Value];
        GLint loc_dimensions = program_data->uniforms[(size_t)Gfx::ProgramId::Creation][(size_t)Gfx::UniformId::Dimensions];

        if (loc_value != -1) glUniform1f(loc_value, (float)Plat_FloatTime());
        if (loc_dimensions != -1) glUniform2f(loc_dimensions, shader.dimensions.x, shader.dimensions.y);

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glTranslatef(translation.x, translation.y, 0);

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY);

        glBindBuffer(GL_ARRAY_BUFFER, geometry->vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geometry->ibo);

        glVertexPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, position));
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, colour));
        glTexCoordPointer(2, GL_FLOAT, sizeof(Rml::Vertex), (const GLvoid*)offsetof(Rml::Vertex, tex_coord));

        glDisable(GL_TEXTURE_2D);

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        glDrawElements(GL_TRIANGLES, geometry->num_indices, GL_UNSIGNED_INT, (const GLvoid*)0);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

        glDisableClientState(GL_TEXTURE_COORD_ARRAY);

        glPopMatrix();

        glUseProgram(0);
    }
}

void RocketRender::BlitLayerToPostprocessPrimary(Rml::LayerHandle layer_handle) {
    if(!render_layers) return;
    const Gfx::FramebufferData& source = render_layers->GetLayer(layer_handle);
    const Gfx::FramebufferData& destination = render_layers->GetPostprocessPrimary();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source.framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, destination.framebuffer);
    glBlitFramebuffer(0, 0, source.width, source.height, 0, 0, destination.width, destination.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

void RocketRender::RenderFilters(Rml::Span<const Rml::CompiledFilterHandle> filter_handles) {
    if(!program_data || !render_layers) return;
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    for (const Rml::CompiledFilterHandle handle : filter_handles) {
        const CompiledFilter& filter = *reinterpret_cast<const CompiledFilter*>(handle);
        
        if (filter.type == FilterType::Passthrough) {
            glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::Passthrough]);
            glBlendFunc(GL_CONSTANT_COLOR, GL_ZERO);
            glBlendColor(filter.blend_factor, filter.blend_factor, filter.blend_factor, filter.blend_factor);
            
            glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessPrimary().color_tex_buffer);
            glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetPostprocessSecondary().framebuffer);
            DrawFullscreenQuad();
            render_layers->SwapPostprocessPrimarySecondary();
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        } else if (filter.type == FilterType::Blur) {
            glDisable(GL_BLEND);
            RenderBlur(filter.sigma, render_layers->GetPostprocessPrimary(), render_layers->GetPostprocessSecondary());
            glEnable(GL_BLEND);
        } else if (filter.type == FilterType::DropShadow) {
            glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::DropShadow]);
            GLint prog = program_data->programs[(size_t)Gfx::ProgramId::DropShadow];
            glUniform4f(glGetUniformLocation(prog, "_color"), filter.color[0]/255.f, filter.color[1]/255.f, filter.color[2]/255.f, filter.color[3]/255.f);
            
            glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetPostprocessSecondary().framebuffer);
            glClearColor(0,0,0,0);
            glClear(GL_COLOR_BUFFER_BIT);
            glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessPrimary().color_tex_buffer);
            DrawFullscreenQuad(filter.offset / Rml::Vector2f(-(float)m_width, (float)m_height));

            if (filter.sigma >= 0.5f) {
                RenderBlur(filter.sigma, render_layers->GetPostprocessSecondary(), render_layers->GetPostprocessTertiary());
            }

            render_layers->SwapPostprocessPrimarySecondary();
            
            glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::Passthrough]);
            glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetPostprocessPrimary().framebuffer);
            glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessSecondary().color_tex_buffer);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            DrawFullscreenQuad();
        } else if (filter.type == FilterType::ColorMatrix) {
            glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::ColorMatrix]);
            glUniformMatrix4fv(glGetUniformLocation(program_data->programs[(size_t)Gfx::ProgramId::ColorMatrix], "_color_matrix"), 1, GL_FALSE, filter.color_matrix.data());
            glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetPostprocessSecondary().framebuffer);
            glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessPrimary().color_tex_buffer);
            DrawFullscreenQuad();
            render_layers->SwapPostprocessPrimarySecondary();
        } else if (filter.type == FilterType::MaskImage) {
            glUseProgram(program_data->programs[(size_t)Gfx::ProgramId::BlendMask]);
            glBindFramebuffer(GL_FRAMEBUFFER, render_layers->GetPostprocessSecondary().framebuffer);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, render_layers->GetPostprocessPrimary().color_tex_buffer);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, render_layers->GetBlendMask().color_tex_buffer);
            DrawFullscreenQuad();
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            render_layers->SwapPostprocessPrimarySecondary();
        }
    }
    
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glUseProgram(0);
}

void RocketRender::RenderBlur(float sigma, const Gfx::FramebufferData& source_destination, const Gfx::FramebufferData& temp) {
    if (sigma <= 0.1f) return;
    
    GLuint prog = program_data->programs[(size_t)Gfx::ProgramId::Blur];
    if (!prog) return;
    glUseProgram(prog);
    
    float effective_sigma = (std::min)(sigma, 2.0f);
    float weights[BLUR_NUM_WEIGHTS];
    float sum = 0.0f;
    for (int i = 0; i < BLUR_NUM_WEIGHTS; i++) {
        weights[i] = expf(-float(i * i) / (2.0f * effective_sigma * effective_sigma));
        sum += weights[i] * (i == 0 ? 1.0f : 2.0f);
    }
    for (int i = 0; i < BLUR_NUM_WEIGHTS; i++) weights[i] /= sum;
    
    GLint loc_weights = program_data->uniforms[(size_t)Gfx::ProgramId::Blur][(size_t)Gfx::UniformId::Weights];
    if (loc_weights == -1) loc_weights = glGetUniformLocation(prog, "_weights[0]");
    if (loc_weights == -1) loc_weights = glGetUniformLocation(prog, "_weights");
    if (loc_weights != -1) glUniform1fv(loc_weights, BLUR_NUM_WEIGHTS, weights);

    GLint loc_offset = program_data->uniforms[(size_t)Gfx::ProgramId::Blur][(size_t)Gfx::UniformId::TexelOffset];
    if (loc_offset == -1) loc_offset = glGetUniformLocation(prog, "_texelOffset");

    GLint loc_tex = program_data->uniforms[(size_t)Gfx::ProgramId::Blur][(size_t)Gfx::UniformId::Tex];
    if (loc_tex == -1) loc_tex = glGetUniformLocation(prog, "_tex");
    if (loc_tex != -1) glUniform1i(loc_tex, 0);

    // Calculate pass step sizes (dilated Gaussian cascade) to reach the requested sigma
    std::vector<float> steps;
    if (sigma <= 2.5f) {
        steps.push_back(1.0f);
    } else {
        float current_sigma = 2.0f;
        float current_step = 1.0f;
        while (current_sigma < sigma && steps.size() < 6) {
            steps.push_back(current_step);
            current_step = (std::min)(current_step * 2.0f, sigma / 2.0f);
            float variance_sum = 0.0f;
            for (float s : steps) variance_sum += s * s;
            current_sigma = 2.0f * sqrtf(variance_sum);
        }
        if (steps.empty()) steps.push_back(1.0f);
    }

    for (float step : steps) {
        // Pass 1: horizontal blur from source_destination -> temp
        glBindFramebuffer(GL_FRAMEBUFFER, temp.framebuffer);
        glBindTexture(GL_TEXTURE_2D, source_destination.color_tex_buffer);
        if (loc_offset != -1) glUniform2f(loc_offset, step / (float)m_width, 0.0f);
        DrawFullscreenQuad();

        // Pass 2: vertical blur from temp -> source_destination
        glBindFramebuffer(GL_FRAMEBUFFER, source_destination.framebuffer);
        glBindTexture(GL_TEXTURE_2D, temp.color_tex_buffer);
        if (loc_offset != -1) glUniform2f(loc_offset, 0.0f, step / (float)m_height);
        DrawFullscreenQuad();
    }
}

void RocketRender::DrawFullscreenQuad() { DrawFullscreenQuad(Rml::Vector2f(0.f), Rml::Vector2f(1.f)); }

void RocketRender::DrawFullscreenQuad(Rml::Vector2f uv_offset, Rml::Vector2f uv_scaling) {
    glEnable(GL_TEXTURE_2D);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    
    glBegin(GL_QUADS);
    glTexCoord2f(uv_offset.x, uv_offset.y); glVertex2f(-1.0f, -1.0f);
    glTexCoord2f(uv_offset.x + uv_scaling.x, uv_offset.y); glVertex2f(1.0f, -1.0f);
    glTexCoord2f(uv_offset.x + uv_scaling.x, uv_offset.y + uv_scaling.y); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(uv_offset.x, uv_offset.y + uv_scaling.y); glVertex2f(-1.0f, 1.0f);
    glEnd();
}

#pragma pop_macro("Assert")

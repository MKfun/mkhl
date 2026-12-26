#include "elementmodelview.h"

#include "modelviewmodel.h"

#include <cmath>

#include "tier0/dbg.h"

#include "glad/glad.h"

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/SystemInterface.h>
#pragma pop_macro("Assert")

namespace Rml
{

namespace
{

const float kModelScale = 0.01f;
const float kRotationSpeed = 45.0f; // degrees per second
const double kMaxFrameDelta = 0.1;

void PerspectiveGL(double fovY, double aspect, double zNear, double zFar)
{
	const double pi = 3.1415926535897932384626433832795;
	const double fH = tan(fovY / 360.0 * pi) * zNear;
	const double fW = fH * aspect;
	glFrustum(-fW, fW, -fH, fH, zNear, zFar);
}

// The instancer has to outlive the RmlUi factory, which keeps a raw pointer.
ElementInstancerGeneric<ElementModelView> g_modelViewInstancer;

} // namespace

ElementModelView::ElementModelView(const String &tag)
    : Element(tag), m_model(new rocketui::modelview::StudioModel())
{
}

ElementModelView::~ElementModelView() = default;

bool ElementModelView::GetIntrinsicDimensions(Vector2f &dimensions, float &ratio)
{
	dimensions = Vector2f(256.0f, 256.0f);
	ratio = 1.0f;
	return true;
}

void ElementModelView::ReloadModel()
{
	m_hasUpdateTime = false;
	m_rotation = 0.0f;

	if (m_source.empty())
	{
		m_model->Unload();
		return;
	}

	if (!m_model->Load(m_source.c_str()))
		Warning("[ModelView] Failed to load model '%s'\n", m_source.c_str());

	ApplySequence();
}

void ElementModelView::ApplySequence()
{
	if (!m_model->IsLoaded())
		return;

	if (m_sequence.empty())
	{
		m_model->SetSequence(0);
		return;
	}

	if (m_model->SetSequenceByName(m_sequence.c_str()) < 0)
		Warning("[ModelView] Sequence '%s' not found in '%s'\n", m_sequence.c_str(), m_source.c_str());
}

void ElementModelView::OnAttributeChange(const ElementAttributes &changed_attributes)
{
	Element::OnAttributeChange(changed_attributes);

	bool sourceChanged = false;
	if (changed_attributes.count("src") != 0 || changed_attributes.count("model") != 0)
	{
		String source = GetAttribute<String>("src", "");
		if (source.empty())
			source = GetAttribute<String>("model", "");

		if (source != m_source)
		{
			m_source = source;
			sourceChanged = true;
		}
	}

	if (changed_attributes.count("sequence") != 0)
		m_sequence = GetAttribute<String>("sequence", "");

	if (changed_attributes.count("rotate") != 0)
		m_rotate = GetAttribute<bool>("rotate", false);

	if (changed_attributes.count("scale") != 0)
	{
		m_scale = GetAttribute<float>("scale", 1.0f);
		if (m_scale <= 0.0f)
			m_scale = 1.0f;
	}

	if (changed_attributes.count("pos-x") != 0)
		m_posX = GetAttribute<float>("pos-x", 0.0f);
	if (changed_attributes.count("pos-y") != 0)
		m_posY = GetAttribute<float>("pos-y", 0.0f);
	if (changed_attributes.count("pos-z") != 0)
		m_posZ = GetAttribute<float>("pos-z", 0.0f);

	if (changed_attributes.count("rot-x") != 0)
		m_rotX = GetAttribute<float>("rot-x", -90.0f);
	if (changed_attributes.count("rot-y") != 0)
		m_rotY = GetAttribute<float>("rot-y", 235.0f);
	if (changed_attributes.count("rot-z") != 0)
		m_rotZ = GetAttribute<float>("rot-z", 0.0f);

	if (changed_attributes.count("cam-x") != 0)
		m_camX = GetAttribute<float>("cam-x", 0.0f);
	if (changed_attributes.count("cam-y") != 0)
		m_camY = GetAttribute<float>("cam-y", 0.0f);
	if (changed_attributes.count("cam-z") != 0)
		m_camZ = GetAttribute<float>("cam-z", -2.0f);

	if (changed_attributes.count("fov") != 0)
	{
		m_fov = GetAttribute<float>("fov", 50.0f);
		if (m_fov < 1.0f)
			m_fov = 1.0f;
		if (m_fov > 179.0f)
			m_fov = 179.0f;
	}

	bool remapChanged = false;
	if (changed_attributes.count("topcolor") != 0)
	{
		m_topColor = GetAttribute<int>("topcolor", -1);
		remapChanged = true;
	}
	if (changed_attributes.count("bottomcolor") != 0)
	{
		m_bottomColor = GetAttribute<int>("bottomcolor", -1);
		remapChanged = true;
	}

	if (sourceChanged)
	{
		ReloadModel();
		m_model->SetRemapColors(m_topColor, m_bottomColor);
	}
	else
	{
		if (changed_attributes.count("sequence") != 0)
			ApplySequence();
		if (remapChanged)
			m_model->SetRemapColors(m_topColor, m_bottomColor);
	}

	DirtyLayout();
}

void ElementModelView::OnResize()
{
}

void ElementModelView::OnUpdate()
{
	const double now = GetSystemInterface()->GetElapsedTime();

	if (!m_hasUpdateTime)
	{
		m_lastUpdateTime = now;
		m_hasUpdateTime = true;
	}

	double dt = now - m_lastUpdateTime;
	m_lastUpdateTime = now;

	if (dt < 0.0)
		dt = 0.0;
	if (dt > kMaxFrameDelta)
		dt = kMaxFrameDelta;

	if (m_model->IsLoaded())
		m_model->AdvanceFrame((float)dt);

	if (m_rotate)
	{
		m_rotation += (float)(dt * kRotationSpeed);
		while (m_rotation >= 360.0f)
			m_rotation -= 360.0f;
		while (m_rotation < 0.0f)
			m_rotation += 360.0f;
	}

	// The client updates the context every frame, but requesting the next
	// update keeps the animation running even if that changes.
	if (Context *context = GetContext())
		context->RequestNextUpdate(0);
}

void ElementModelView::OnRender()
{
	if (!m_model->IsLoaded())
		return;

	Context *context = GetContext();
	if (!context)
		return;

	const Vector2i contextDimensions = context->GetDimensions();
	if (contextDimensions.x <= 0 || contextDimensions.y <= 0)
		return;

	const Vector2f position = GetAbsoluteOffset(BoxArea::Content);
	const Vector2f size = GetBox().GetSize(BoxArea::Content);

	int x = (int)std::floor(position.x);
	int y = (int)std::floor(position.y);
	int width = (int)std::floor(size.x);
	int height = (int)std::floor(size.y);

	if (width <= 0 || height <= 0)
		return;

	// RmlUi uses a top-left origin, OpenGL uses a bottom-left one.
	int glY = contextDimensions.y - y - height;

	// Skip elements that are completely outside of the framebuffer.
	if (x >= contextDimensions.x || glY >= contextDimensions.y || x + width <= 0 || glY + height <= 0)
		return;

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();

	glActiveTexture(GL_TEXTURE0);
	m_model->FlushPendingTextureDeletes();
	m_model->EnsureTextures();

	// Immediate mode must not be mixed with the client arrays left over from
	// the RmlUi geometry pass.
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	glUseProgram(0);

	glViewport(x, glY, width, height);
	glScissor(x, glY, width, height);
	glEnable(GL_SCISSOR_TEST);

	// Only the depth buffer needs clearing; the element's background should
	// stay visible around the model.
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);
	glDepthRange(0.0, 1.0);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);

	glEnable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_CULL_FACE);
	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_TEXTURE_2D);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	PerspectiveGL((double)m_fov, (double)width / (double)height, 0.1, 10.0);

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glTranslatef(m_camX, m_camY, m_camZ);
	glRotatef(m_rotY + m_rotation, 0.0f, 1.0f, 0.0f); // yaw
	glRotatef(m_rotX, 1.0f, 0.0f, 0.0f);               // pitch
	glRotatef(m_rotZ, 0.0f, 0.0f, 1.0f);               // roll
	const float scale = kModelScale * m_scale;
	glScalef(scale, scale, scale);
	glTranslatef(m_posX, m_posY, m_posZ);

	m_model->DrawModel();

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopClientAttrib();
	glPopAttrib();
}

void RegisterModelViewElement()
{
	Factory::RegisterElementInstancer("modelview", &g_modelViewInstancer);
}

} // namespace Rml

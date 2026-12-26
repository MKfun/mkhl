// RML element that renders a GoldSrc studio model directly with OpenGL.
//
// Supported attributes:
//   src / model : path to the .mdl file, relative to the game directory.
//   sequence    : sequence label (for example "idle01") or numeric index.
//   rotate      : when "1"/"true", the model slowly spins around its vertical
//                 axis (adds to yaw).
//   scale       : model scale multiplier (default 1.0).
//   pos-x/y/z   : model translation (world units, scaled like the model).
//   rot-x/y/z   : base rotation in degrees (defaults: pitch -90, yaw 235, roll 0).
//   cam-x/y/z   : camera offset (default: 0, 0, -2).
//   fov         : camera field of view in degrees (default: 50).

#ifndef MKHL_ELEMENTMODELVIEW_H
#define MKHL_ELEMENTMODELVIEW_H

#include <memory>

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core/Element.h>
#pragma pop_macro("Assert")

namespace rocketui
{
namespace modelview
{
class StudioModel;
}
} // namespace rocketui

namespace Rml
{

class ElementModelView : public Element
{
public:
	RMLUI_RTTI_DefineWithParent(ElementModelView, Element)

	ElementModelView(const String &tag);
	~ElementModelView() override;

	/// Provides a default size when the document does not set one.
	bool GetIntrinsicDimensions(Vector2f &dimensions, float &ratio) override;

protected:
	void OnUpdate() override;
	void OnRender() override;
	void OnResize() override;
	void OnAttributeChange(const ElementAttributes &changed_attributes) override;

private:
	void ReloadModel();
	void ApplySequence();

	String m_source;
	String m_sequence;
	bool m_rotate = false;
	float m_scale = 1.0f;
	float m_posX = 0.0f;
	float m_posY = 0.0f;
	float m_posZ = 0.0f;
	float m_rotX = -90.0f;  // pitch
	float m_rotY = 235.0f;  // yaw
	float m_rotZ = 0.0f;    // roll
	float m_camX = 0.0f;
	float m_camY = 0.0f;
	float m_camZ = -2.0f;
	float m_fov = 50.0f;
	int m_topColor = -1;
	int m_bottomColor = -1;

	// Degrees added to yaw when rotate="1".
	float m_rotation = 0.0f;
	double m_lastUpdateTime = 0.0;
	bool m_hasUpdateTime = false;

	std::unique_ptr<rocketui::modelview::StudioModel> m_model;
};

/// Registers the <modelview> element with RmlUi. Must be called after
/// Rml::Initialise().
void RegisterModelViewElement();

} // namespace Rml

#endif // MKHL_ELEMENTMODELVIEW_H

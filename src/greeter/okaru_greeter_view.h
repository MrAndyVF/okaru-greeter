#pragma once

// OKARU: greeter con el mismo diseño que la pantalla de bloqueo de la shell (okaru_lock_view): wallpaper con
// mucho blur bajo un velo oscuro, logo 郁 + OKARU con un degradado de la paleta, usuario y campo de contraseña
// rectangular con candado en JetBrains Mono, y abajo un selector de sesión en lugar de los botones de energía.
// Texto siempre claro sobre el velo. Entra desde negro con el contenido en cascada y, al iniciar la sesión, sale
// en orden inverso fundiéndose a negro.
//
// La autenticación, el foco y la edición siguen en GreeterSurface: la vista toma su Input de contraseña (lo deja
// invisible, sin placeholder) y dibuja encima los puntos o el texto de ayuda.

#include "greeter/okaru_framebuffer.h"
#include "render/core/image_file_loader.h"
#include "render/core/texture_handle.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class Box;
class Glyph;
class ImageNode;
class Input;
class InputArea;
class Label;
class Node;
class Renderer;
class TextureManager;

namespace greeter {

  struct OkaruGreeterState {
    std::string user;
    bool canSwitchUser = false; // más de un usuario: clic en el nombre para cambiar
    std::size_t passwordLength = 0;
    std::string placeholder;
    std::string status;
    bool statusError = false;
    std::string session; // nombre de la sesión elegida
    bool canSwitchSession = false;
  };

  // Texto de ayuda del campo en el idioma del sistema (el greeter no tiene catálogo de traducciones):
  // español si LC_ALL / LC_MESSAGES / LANG empieza por "es", inglés en otro caso.
  [[nodiscard]] std::string okaruPasswordPlaceholder();

  // El fondo: wallpaper reducido y con blur fuerte en CPU (el greeter no tiene blur de GPU).
  [[nodiscard]] std::optional<LoadedImageFile> loadBlurredWallpaper(const std::string& path);

  class OkaruGreeterView {
  public:
    void build(Node& root);
    void adoptPasswordField(Input* field);
    void setOnNextUser(std::function<void()> callback) { m_onNextUser = std::move(callback); }
    void setOnNextSession(std::function<void()> callback) { m_onNextSession = std::move(callback); }
    void setOnPreviousSession(std::function<void()> callback) { m_onPreviousSession = std::move(callback); }
    void layout(
        Renderer& renderer, TextureManager& textures, float x, float y, float width, float height,
        const OkaruGreeterState& state
    );
    // 0 = oculto, 1 = visible: logo, usuario, campo y sesión aparecen en cascada con un leve ascenso.
    void setReveal(float reveal);
    // 0 = nada, 1 = negro: el fundido de entrada y el de salida al iniciar la sesión.
    void setBlackout(float amount);
    // El primer cuadro del tema de Plymouth (logo del firmware y marca de agua, donde los pone two-step) sobre el
    // negro de entrada; se va con el negro.
    void setBootSplash(BootSplash splash) { m_pendingSplash = std::move(splash); }

  private:
    struct RevealItem {
      Node* node = nullptr;
      float x = 0.0f;
      float y = 0.0f;
      int step = 0;
    };

    void applyReveal();
    void syncTexture(
        TextureManager& textures, ImageNode* node, TextureHandle& handle, std::string& key, const std::string& path,
        const std::string& wanted, int size
    );

    Box* m_veil = nullptr;
    ImageNode* m_logo = nullptr;
    TextureHandle m_logoTexture{};
    std::string m_logoKey;
    Label* m_user = nullptr;
    InputArea* m_userArea = nullptr;
    Glyph* m_lockIcon = nullptr;
    Box* m_field = nullptr;
    Label* m_fieldText = nullptr;
    Label* m_status = nullptr;
    Box* m_session = nullptr;
    Label* m_sessionLabel = nullptr;
    InputArea* m_sessionArea = nullptr;
    bool m_sessionHovered = false;
    Input* m_input = nullptr;
    Box* m_blackout = nullptr;
    struct SplashImage {
      ImageNode* node = nullptr;
      TextureHandle texture{};
    };
    SplashImage m_firmwareLogo;
    SplashImage m_watermark;
    std::optional<BootSplash> m_pendingSplash;
    int m_firmwareLogoX = 0;
    int m_firmwareLogoY = 0;
    float m_watermarkH = 0.5f;
    float m_watermarkV = 0.5f;
    std::vector<RevealItem> m_revealItems;
    float m_reveal = 1.0f;
    float m_revealShift = 0.0f;
    std::function<void()> m_onNextUser;
    std::function<void()> m_onNextSession;
    std::function<void()> m_onPreviousSession;
  };

} // namespace greeter

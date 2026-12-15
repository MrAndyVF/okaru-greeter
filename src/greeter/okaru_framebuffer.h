#pragma once

// OKARU: transición continua entre el arranque, el greeter y la sesión.
// - Al salir, el greeter deja su último cuadro (fondo desenfocado + velo) en /dev/fb0: es lo que muestra el kernel
//   en el hueco entre que el compositor del greeter suelta la pantalla y la sesión toma la suya.
// - En el primer arranque del greeter se dibuja el logo del firmware (ACPI BGRT) donde lo deja el tema bgrt de
//   Plymouth, para fundir desde él.

#include "render/core/image_file_loader.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace greeter {

  // Píxeles RGBA de abajo hacia arriba (como los da glReadPixels). Escala por recorte si el tamaño no coincide.
  // Solo framebuffers de 32 bpp (XRGB8888). Devuelve false si no hay fb0 o no se puede escribir.
  bool writeFramebuffer(
      std::span<const std::uint8_t> rgbaBottomUp, int width, int height,
      const std::string& fbDir = "/sys/class/graphics/fb0", const std::string& device = "/dev/fb0"
  );

  // BMP sin comprimir de 24 o 32 bpp (el formato de la imagen BGRT) → RGBA de arriba hacia abajo.
  [[nodiscard]] std::optional<LoadedImageFile> decodeBmp(std::span<const std::uint8_t> data);

  struct FirmwareLogo {
    LoadedImageFile image;
    int x = 0; // posición en píxeles de la pantalla del firmware
    int y = 0;
  };

  // /sys/firmware/acpi/bgrt: imagen y posición, si el firmware la publica.
  [[nodiscard]] std::optional<FirmwareLogo> loadFirmwareLogo(const std::string& dir = "/sys/firmware/acpi/bgrt");

  // Lo que el tema de Plymouth activo (módulo two-step) deja en pantalla, para que el greeter nazca de ello.
  struct PlymouthTheme {
    std::string imageDir;
    bool firmwareBackground = false; // [boot-up] UseFirmwareBackground
    float watermarkH = 0.5F;         // WatermarkHorizontalAlignment
    float watermarkV = 0.5F;         // WatermarkVerticalAlignment
  };
  // Lee un .plymouth; nullopt si no es two-step (otros módulos no tienen esa disposición).
  [[nodiscard]] std::optional<PlymouthTheme> parsePlymouthTheme(const std::string& text);

  struct BootSplash {
    std::optional<FirmwareLogo> firmware;
    std::optional<LoadedImageFile> watermark;
    float watermarkH = 0.5F;
    float watermarkV = 0.5F;
  };
  // Tema activo (/etc/plymouth/plymouthd.conf o plymouthd.defaults): logo del firmware y marca de agua.
  [[nodiscard]] BootSplash loadBootSplash();

  // true solo en el primer greeter del arranque (marca en XDG_RUNTIME_DIR, que el script de sesión deja en /tmp).
  [[nodiscard]] bool firstGreeterOfBoot();

} // namespace greeter

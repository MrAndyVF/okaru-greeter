// BMP del logo BGRT y escritura a un framebuffer falso (directorio sysfs y dispositivo en archivos temporales).
#include "greeter/okaru_framebuffer.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
  void put(std::vector<std::uint8_t>& d, std::size_t at, std::uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) {
      d[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v >> (8 * i));
    }
  }
  void writeText(const std::filesystem::path& p, const char* text) { std::ofstream(p) << text; }
} // namespace

int main() {
  // BMP 24 bpp de 3×2, de abajo hacia arriba: filas de 9 bytes + 3 de relleno.
  std::vector<std::uint8_t> bmp(54 + 12 * 2, 0);
  bmp[0] = 'B';
  bmp[1] = 'M';
  put(bmp, 10, 54, 4);
  put(bmp, 18, 3, 4);
  put(bmp, 22, 2, 4);
  put(bmp, 28, 24, 2);
  bmp[54 + 12 + 0] = 30; // fila de arriba, primer píxel: B=30 G=20 R=10
  bmp[54 + 12 + 1] = 20;
  bmp[54 + 12 + 2] = 10;
  const auto image = greeter::decodeBmp(bmp);
  assert(image && image->width == 3 && image->height == 2);
  assert(image->rgba[0] == 10 && image->rgba[1] == 20 && image->rgba[2] == 30 && image->rgba[3] == 255);
  assert(image->rgba[3 * 4] == 0); // fila de abajo
  bmp.resize(60);
  assert(!greeter::decodeBmp(bmp)); // truncado
  assert(!greeter::decodeBmp(std::vector<std::uint8_t>(10, 0)));

  // Framebuffer 4×2 con stride 20; fuente 2×1 RGBA (rojo, verde) → cada mitad de un color.
  const auto dir = std::filesystem::temp_directory_path() / "okaru-fb-test";
  std::filesystem::create_directories(dir);
  writeText(dir / "virtual_size", "4,2\n");
  writeText(dir / "bits_per_pixel", "32\n");
  writeText(dir / "stride", "20\n");
  writeText(dir / "fb", "");
  const std::vector<std::uint8_t> src{255, 0, 0, 255, 0, 255, 0, 255};
  assert(greeter::writeFramebuffer(src, 2, 1, dir.string(), (dir / "fb").string()));
  std::ifstream in(dir / "fb", std::ios::binary);
  const std::vector<std::uint8_t> fb{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  assert(fb.size() == 40);
  assert(fb[0] == 0 && fb[1] == 0 && fb[2] == 255);   // (0,0) rojo en BGRX
  assert(fb[3 * 4 + 1] == 255 && fb[3 * 4 + 2] == 0); // (3,0) verde
  assert(fb[20 + 3 * 4 + 1] == 255);                  // segunda fila
  writeText(dir / "bits_per_pixel", "16\n");
  assert(!greeter::writeFramebuffer(src, 2, 1, dir.string(), (dir / "fb").string()));
  std::filesystem::remove_all(dir);

  // Tema two-step: alineaciones de la marca de agua y fondo del firmware; otros módulos no cuentan.
  const auto theme = greeter::parsePlymouthTheme(
      "[Plymouth Theme]\nName=okaru-bgrt\nModuleName=two-step\n\n[two-step]\nImageDir=/x/okaru-bgrt\n"
      "WatermarkHorizontalAlignment=.5\nWatermarkVerticalAlignment=.92\n\n[boot-up]\nUseFirmwareBackground=true\n"
      "\n[shutdown]\nUseFirmwareBackground=false\n"
  );
  assert(theme && theme->imageDir == "/x/okaru-bgrt" && theme->firmwareBackground);
  assert(
      theme->watermarkH > 0.49F && theme->watermarkH < 0.51F && theme->watermarkV > 0.91F && theme->watermarkV < 0.93F
  );
  assert(!greeter::parsePlymouthTheme("[Plymouth Theme]\nModuleName=script\n"));
  std::puts("okaru-framebuffer: ok");
  return 0;
}

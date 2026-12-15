#include "greeter/okaru_framebuffer.h"

#include <algorithm>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <sstream>
#include <unistd.h>
#include <vector>

namespace greeter {

  namespace {

    std::string readSmall(const std::string& path) {
      std::ifstream in(path);
      std::stringstream text;
      text << in.rdbuf();
      return text.str();
    }

    std::uint32_t le(std::span<const std::uint8_t> d, std::size_t at, int bytes) {
      std::uint32_t v = 0;
      for (int i = bytes - 1; i >= 0; --i) {
        v = (v << 8) | d[at + static_cast<std::size_t>(i)];
      }
      return v;
    }

  } // namespace

  bool writeFramebuffer(
      std::span<const std::uint8_t> rgba, int width, int height, const std::string& fbDir, const std::string& device
  ) {
    int fbW = 0;
    int fbH = 0;
    char comma = 0;
    std::istringstream(readSmall(fbDir + "/virtual_size")) >> fbW >> comma >> fbH;
    const int bpp = std::atoi(readSmall(fbDir + "/bits_per_pixel").c_str());
    const int stride = std::atoi(readSmall(fbDir + "/stride").c_str());
    if (fbW <= 0
        || fbH <= 0
        || bpp != 32
        || stride < fbW * 4
        || width <= 0
        || height <= 0
        || rgba.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4) {
      return false;
    }

    // Recorte centrado (cover) por vecino más cercano: el cuadro es un fondo desenfocado, no se nota.
    const double scale = std::max(static_cast<double>(fbW) / width, static_cast<double>(fbH) / height);
    const double offX = (width * scale - fbW) * 0.5;
    const double offY = (height * scale - fbH) * 0.5;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(stride) * static_cast<std::size_t>(fbH), 0);
    for (int y = 0; y < fbH; ++y) {
      const int sy = std::clamp(static_cast<int>((y + offY) / scale), 0, height - 1);
      const std::size_t srcRow = static_cast<std::size_t>(height - 1 - sy) * static_cast<std::size_t>(width) * 4;
      std::uint8_t* dst = out.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride);
      for (int x = 0; x < fbW; ++x) {
        const int sx = std::clamp(static_cast<int>((x + offX) / scale), 0, width - 1);
        const std::uint8_t* p = rgba.data() + srcRow + static_cast<std::size_t>(sx) * 4;
        dst[x * 4 + 0] = p[2]; // XRGB8888 en little endian: B, G, R, X
        dst[x * 4 + 1] = p[1];
        dst[x * 4 + 2] = p[0];
        dst[x * 4 + 3] = 0;
      }
    }

    const int fd = ::open(device.c_str(), O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
      return false;
    }
    std::size_t done = 0;
    while (done < out.size()) {
      const ssize_t n = ::write(fd, out.data() + done, out.size() - done);
      if (n <= 0) {
        break;
      }
      done += static_cast<std::size_t>(n);
    }
    ::close(fd);
    return done == out.size();
  }

  std::optional<LoadedImageFile> decodeBmp(std::span<const std::uint8_t> d) {
    if (d.size() < 54 || d[0] != 'B' || d[1] != 'M') {
      return std::nullopt;
    }
    const std::uint32_t offset = le(d, 10, 4);
    const auto w = static_cast<std::int32_t>(le(d, 18, 4));
    const auto rawH = static_cast<std::int32_t>(le(d, 22, 4));
    const std::uint32_t bpp = le(d, 28, 2);
    const std::uint32_t compression = le(d, 30, 4);
    const bool topDown = rawH < 0;
    const std::int32_t h = topDown ? -rawH : rawH;
    // 32 bpp puede venir con BI_BITFIELDS (3) en el orden estándar BGRA; no se admite otra cosa.
    if (w <= 0
        || h <= 0
        || w > 8192
        || h > 8192
        || (bpp != 24 && bpp != 32)
        || (compression != 0 && !(compression == 3 && bpp == 32))) {
      return std::nullopt;
    }
    const std::size_t bytesPerPixel = bpp / 8;
    const std::size_t rowSize = (static_cast<std::size_t>(w) * bytesPerPixel + 3) & ~std::size_t{3};
    if (offset > d.size() || d.size() - offset < rowSize * static_cast<std::size_t>(h)) {
      return std::nullopt;
    }
    LoadedImageFile image;
    image.width = w;
    image.height = h;
    image.rgba.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
    for (std::int32_t y = 0; y < h; ++y) {
      const std::size_t srcY = topDown ? static_cast<std::size_t>(y) : static_cast<std::size_t>(h - 1 - y);
      const std::uint8_t* src = d.data() + offset + srcY * rowSize;
      std::uint8_t* dst = image.rgba.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(w) * 4;
      for (std::int32_t x = 0; x < w; ++x) {
        const std::uint8_t* p = src + static_cast<std::size_t>(x) * bytesPerPixel;
        dst[x * 4 + 0] = p[2];
        dst[x * 4 + 1] = p[1];
        dst[x * 4 + 2] = p[0];
        dst[x * 4 + 3] = 255; // el canal alfa de BGRT no es confiable: el logo va sobre negro
      }
    }
    return image;
  }

  std::optional<FirmwareLogo> loadFirmwareLogo(const std::string& dir) {
    if (std::atoi(readSmall(dir + "/status").c_str()) != 1) {
      return std::nullopt; // el firmware no lo mostró: Plymouth tampoco lo usa
    }
    std::ifstream in(dir + "/image", std::ios::binary);
    const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    auto image = decodeBmp(data);
    if (!image) {
      return std::nullopt;
    }
    return FirmwareLogo{
        .image = std::move(*image),
        .x = std::atoi(readSmall(dir + "/xoffset").c_str()),
        .y = std::atoi(readSmall(dir + "/yoffset").c_str()),
    };
  }

  std::optional<PlymouthTheme> parsePlymouthTheme(const std::string& text) {
    PlymouthTheme theme;
    bool twoStep = false;
    std::string section;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.starts_with('[')) {
        section = line.substr(1, line.find(']') - 1);
        continue;
      }
      const auto eq = line.find('=');
      if (eq == std::string::npos) {
        continue;
      }
      const std::string key = line.substr(0, eq);
      const std::string value = line.substr(eq + 1);
      if (section == "Plymouth Theme" && key == "ModuleName") {
        twoStep = value == "two-step";
      } else if (section == "two-step" && key == "ImageDir") {
        theme.imageDir = value;
      } else if (section == "two-step" && key == "WatermarkHorizontalAlignment") {
        theme.watermarkH = std::strtof(value.c_str(), nullptr);
      } else if (section == "two-step" && key == "WatermarkVerticalAlignment") {
        theme.watermarkV = std::strtof(value.c_str(), nullptr);
      } else if (section == "boot-up" && key == "UseFirmwareBackground") {
        theme.firmwareBackground = value == "true";
      }
    }
    if (!twoStep) {
      return std::nullopt;
    }
    return theme;
  }

  BootSplash loadBootSplash() {
    BootSplash splash;
    std::string name;
    for (const char* conf : {"/etc/plymouth/plymouthd.conf", "/usr/share/plymouth/plymouthd.defaults"}) {
      std::istringstream lines(readSmall(conf));
      for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("Theme=")) {
          name = line.substr(6);
        }
      }
      if (!name.empty()) {
        break;
      }
    }
    if (name.empty() || name.find('/') != std::string::npos) {
      return splash;
    }
    const std::string dir = "/usr/share/plymouth/themes/" + name;
    const auto theme = parsePlymouthTheme(readSmall(dir + "/" + name + ".plymouth"));
    if (!theme) {
      return splash;
    }
    if (theme->firmwareBackground) {
      splash.firmware = loadFirmwareLogo();
    }
    if (!theme->imageDir.empty()) {
      if (auto watermark = loadImageFile(theme->imageDir + "/watermark.png")) {
        splash.watermark = std::move(*watermark);
      }
    }
    splash.watermarkH = theme->watermarkH;
    splash.watermarkV = theme->watermarkV;
    return splash;
  }

  bool firstGreeterOfBoot() {
    // Una vez por proceso: todas las pantallas del mismo greeter reciben la misma respuesta.
    static const bool first = [] {
      const char* runtime = std::getenv("XDG_RUNTIME_DIR");
      if (runtime == nullptr || *runtime == '\0') {
        return false;
      }
      const std::string mark = std::string(runtime) + "/okaru-greeter-booted";
      const int fd = ::open(mark.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
      if (fd < 0) {
        return false;
      }
      ::close(fd);
      return true;
    }();
    return first;
  }

} // namespace greeter

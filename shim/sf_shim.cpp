// sf_shim.cpp -- implementacion SDL2/OpenGL/FreeType de la capa sf:: minima
// para Extreme Tux Racer en PortMaster (ver sf_shim.hpp). Porter: Smok.
#include "sf_shim.hpp"

#include <SDL.h>
#include <GL/gl.h>
// FBO resuelto en runtime: vale para Mesa (x86) y gl4es (consola) sin
// depender de glext.h de cada plataforma.
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
typedef void (*PFN_genfb)(int, unsigned int*);
typedef void (*PFN_delfb)(int, const unsigned int*);
typedef void (*PFN_bindfb)(unsigned int, unsigned int);
typedef void (*PFN_fbtex)(unsigned int, unsigned int, unsigned int, unsigned int, int);
typedef unsigned int (*PFN_fbstatus)(unsigned int);
static PFN_genfb pGenFB = nullptr;
static PFN_delfb pDelFB = nullptr;
static PFN_bindfb pBindFB = nullptr;
static PFN_fbtex pFBTex = nullptr;
static PFN_fbstatus pFBStatus = nullptr;
static bool resolveFBO() {
    if (pGenFB) return true;
    pGenFB = (PFN_genfb)SDL_GL_GetProcAddress("glGenFramebuffers");
    pDelFB = (PFN_delfb)SDL_GL_GetProcAddress("glDeleteFramebuffers");
    pBindFB = (PFN_bindfb)SDL_GL_GetProcAddress("glBindFramebuffer");
    pFBTex = (PFN_fbtex)SDL_GL_GetProcAddress("glFramebufferTexture2D");
    pFBStatus = (PFN_fbstatus)SDL_GL_GetProcAddress("glCheckFramebufferStatus");
    return pGenFB && pDelFB && pBindFB && pFBTex && pFBStatus;
}
#define glGenFramebuffers(n, ids) do { if (resolveFBO()) pGenFB(n, ids); } while (0)
#define glDeleteFramebuffers(n, ids) do { if (resolveFBO()) pDelFB(n, ids); } while (0)
#define glBindFramebuffer(t, f) do { if (resolveFBO()) pBindFB(t, f); } while (0)
#define glFramebufferTexture2D(t, a, tt, tex, l) do { if (resolveFBO()) pFBTex(t, a, tt, tex, l); } while (0)
#define glCheckFramebufferStatus(t) (resolveFBO() ? pFBStatus(t) : 0)
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <tuple>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
// stb_vorbis se compila aparte (sf_vorbis.c) para no mezclar C/C++ aqui.
extern "C" {
typedef struct stb_vorbis stb_vorbis;
stb_vorbis* stb_vorbis_open_filename(const char* filename, int* error, void* alloc);
void stb_vorbis_close(stb_vorbis* f);
int stb_vorbis_seek_start(stb_vorbis* f);
int stb_vorbis_get_samples_float_interleaved(stb_vorbis* f, int channels, float* buffer, int num_floats);
struct stb_vorbis_info { unsigned int sample_rate; int channels; unsigned int setup_memory_required;
                         unsigned int setup_temp_memory_required; unsigned int temp_memory_required;
                         int max_frame_size; };
stb_vorbis_info stb_vorbis_get_info(stb_vorbis* f);
}

namespace sf {

const Color Color::Black(0, 0, 0);
const Color Color::White(255, 255, 255);
const Color Color::Red(255, 0, 0);
const Color Color::Green(0, 255, 0);
const Color Color::Blue(0, 0, 255);
const Color Color::Yellow(255, 255, 0);
const Color Color::Magenta(255, 0, 255);
const Color Color::Cyan(0, 255, 255);
const Color Color::Transparent(0, 0, 0, 0);
const RenderStates RenderStates::Default;

// ==================================================================== estado global
static bool g_sdlVideo = false;
static bool g_glAlive = false;
static Vector2i g_mousePos(320, 240);
static Vector2u g_windowSize(640, 480);
static std::deque<Event> g_eventQueue;

static bool envFlag(const char* name) {
    const char* v = std::getenv(name);
    return v && v[0] && std::strcmp(v, "0") != 0;
}

static void ensureSDLVideo() {
    if (g_sdlVideo) return;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0)
        std::fprintf(stderr, "[etr-shim] SDL_InitSubSystem(video): %s\n", SDL_GetError());
    g_sdlVideo = true;
}

// ==================================================================== teclado/raton/mando
static SDL_Scancode toScancode(Keyboard::Key k) {
    using K = Keyboard;
    if (k >= K::A && k <= K::Z) return (SDL_Scancode)(SDL_SCANCODE_A + (k - K::A));
    if (k >= K::Num0 && k <= K::Num9)
        return k == K::Num0 ? SDL_SCANCODE_0 : (SDL_Scancode)(SDL_SCANCODE_1 + (k - K::Num1));
    if (k >= K::F1 && k <= K::F12) return (SDL_Scancode)(SDL_SCANCODE_F1 + (k - K::F1));
    switch (k) {
        case K::Escape: return SDL_SCANCODE_ESCAPE;
        case K::LControl: return SDL_SCANCODE_LCTRL;
        case K::RControl: return SDL_SCANCODE_RCTRL;
        case K::LShift: return SDL_SCANCODE_LSHIFT;
        case K::RShift: return SDL_SCANCODE_RSHIFT;
        case K::LAlt: return SDL_SCANCODE_LALT;
        case K::RAlt: return SDL_SCANCODE_RALT;
        case K::Space: return SDL_SCANCODE_SPACE;
        case K::Return: return SDL_SCANCODE_RETURN;
        case K::Enter: return SDL_SCANCODE_KP_ENTER;
        case K::BackSpace: return SDL_SCANCODE_BACKSPACE;
        case K::Tab: return SDL_SCANCODE_TAB;
        case K::Left: return SDL_SCANCODE_LEFT;
        case K::Right: return SDL_SCANCODE_RIGHT;
        case K::Up: return SDL_SCANCODE_UP;
        case K::Down: return SDL_SCANCODE_DOWN;
        case K::Home: return SDL_SCANCODE_HOME;
        case K::End: return SDL_SCANCODE_END;
        case K::Insert: return SDL_SCANCODE_INSERT;
        case K::Delete: return SDL_SCANCODE_DELETE;
        case K::PageUp: return SDL_SCANCODE_PAGEUP;
        case K::PageDown: return SDL_SCANCODE_PAGEDOWN;
        default: return SDL_SCANCODE_UNKNOWN;
    }
}
static Keyboard::Key fromScancode(SDL_Scancode sc) {
    using K = Keyboard;
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return (K::Key)(K::A + (sc - SDL_SCANCODE_A));
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (K::Key)(K::Num1 + (sc - SDL_SCANCODE_1));
    if (sc == SDL_SCANCODE_0) return K::Num0;
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (K::Key)(K::F1 + (sc - SDL_SCANCODE_F1));
    switch (sc) {
        case SDL_SCANCODE_ESCAPE: return K::Escape;
        case SDL_SCANCODE_LCTRL: return K::LControl;
        case SDL_SCANCODE_RCTRL: return K::RControl;
        case SDL_SCANCODE_LSHIFT: return K::LShift;
        case SDL_SCANCODE_RSHIFT: return K::RShift;
        case SDL_SCANCODE_LALT: return K::LAlt;
        case SDL_SCANCODE_RALT: return K::RAlt;
        case SDL_SCANCODE_SPACE: return K::Space;
        case SDL_SCANCODE_RETURN: return K::Return;
        case SDL_SCANCODE_KP_ENTER: return K::Enter;
        case SDL_SCANCODE_BACKSPACE: return K::BackSpace;
        case SDL_SCANCODE_TAB: return K::Tab;
        case SDL_SCANCODE_LEFT: return K::Left;
        case SDL_SCANCODE_RIGHT: return K::Right;
        case SDL_SCANCODE_UP: return K::Up;
        case SDL_SCANCODE_DOWN: return K::Down;
        case SDL_SCANCODE_HOME: return K::Home;
        case SDL_SCANCODE_END: return K::End;
        case SDL_SCANCODE_INSERT: return K::Insert;
        case SDL_SCANCODE_DELETE: return K::Delete;
        case SDL_SCANCODE_PAGEUP: return K::PageUp;
        case SDL_SCANCODE_PAGEDOWN: return K::PageDown;
        case SDL_SCANCODE_EQUALS: return K::Equal;
        case SDL_SCANCODE_MINUS: return K::Dash;
        case SDL_SCANCODE_KP_PLUS: return K::Add;
        case SDL_SCANCODE_KP_MINUS: return K::Subtract;
        case SDL_SCANCODE_KP_MULTIPLY: return K::Multiply;
        case SDL_SCANCODE_KP_DIVIDE: return K::Divide;
        default: return K::Unknown;
    }
}
bool Keyboard::isKeyPressed(Key key) {
    SDL_Scancode sc = toScancode(key);
    if (sc == SDL_SCANCODE_UNKNOWN) return false;
    const Uint8* state = SDL_GetKeyboardState(nullptr);
    return state && state[sc];
}
Vector2i Mouse::getPosition() { return g_mousePos; }
bool Mouse::isButtonPressed(Button b) {
    Uint32 m = SDL_GetMouseState(nullptr, nullptr);
    return m & SDL_BUTTON(b == Left ? SDL_BUTTON_LEFT : b == Right ? SDL_BUTTON_RIGHT : SDL_BUTTON_MIDDLE);
}
bool Joystick::isConnected(unsigned int id) {
    if (!g_sdlVideo) return id == 0;   // antes de crear ventana: no inicializar SDL aun
    return (int)id < SDL_NumJoysticks();
}
unsigned int Joystick::getButtonCount(unsigned int) { return 16; }
bool Joystick::hasAxis(unsigned int, Axis) { return true; }

VideoMode VideoMode::getDesktopMode() {
    if (envFlag("ETR_FORCE_640")) return VideoMode(640, 480, 32);
    ensureSDLVideo();
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0)
        return VideoMode((unsigned)dm.w, (unsigned)dm.h, 32);
    return VideoMode(800, 600, 32);
}
void* Context::getFunction(const char* name) { return SDL_GL_GetProcAddress(name); }

// ==================================================================== imagen/textura
void Image::create(unsigned int w, unsigned int h, const Uint8* rgba) {
    size_ = Vector2u(w, h);
    pixels.assign(rgba, rgba + (std::size_t)w * h * 4);
}
bool Image::loadFromFile(const std::string& filename) {
    int w, h, comp;
    stbi_set_flip_vertically_on_load(0);
    unsigned char* data = stbi_load(filename.c_str(), &w, &h, &comp, 4);
    if (!data) { std::fprintf(stderr, "[etr-shim] Image no carga: %s\n", filename.c_str()); return false; }
    create((unsigned)w, (unsigned)h, data);
    stbi_image_free(data);
    return true;
}
bool Image::saveToFile(const std::string& filename) const {
    if (pixels.empty()) return false;
    return stbi_write_png(filename.c_str(), (int)size_.x, (int)size_.y, 4, pixels.data(), (int)size_.x * 4) != 0;
}
void Image::flipVertically() {
    std::size_t row = (std::size_t)size_.x * 4;
    std::vector<Uint8> tmp(row);
    for (unsigned int y = 0; y < size_.y / 2; y++) {
        Uint8* a = pixels.data() + y * row;
        Uint8* b = pixels.data() + (size_.y - 1 - y) * row;
        std::memcpy(tmp.data(), a, row);
        std::memcpy(a, b, row);
        std::memcpy(b, tmp.data(), row);
    }
}

Texture::~Texture() {
    if (id_ && g_glAlive) glDeleteTextures(1, &id_);
}
static void applyTexParams(unsigned int id, bool smooth, bool repeated) {
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeated ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeated ? GL_REPEAT : GL_CLAMP_TO_EDGE);
}
bool Texture::loadFromFile(const std::string& filename) {
    int w, h, comp;
    // SFML sube la imagen tal cual: v=0 es el borde superior. El codigo
    // GL crudo del juego (HUD, skybox, objetos) cuenta con eso.
    stbi_set_flip_vertically_on_load(0);
    unsigned char* data = stbi_load(filename.c_str(), &w, &h, &comp, 4);
    if (!data) { std::fprintf(stderr, "[etr-shim] Texture no carga: %s\n", filename.c_str()); return false; }
    if (!id_) glGenTextures(1, &id_);
    size_ = Vector2u((unsigned)w, (unsigned)h);
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);
    applyTexParams(id_, smooth_, repeated_);
    return true;
}
bool Texture::create(unsigned int w, unsigned int h) {
    if (!id_) glGenTextures(1, &id_);
    size_ = Vector2u(w, h);
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)w, (int)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    applyTexParams(id_, true, false);
    return true;
}
void Texture::update(const Window& window) {
    // captura de pantalla: lee el framebuffer actual
    if (!id_) create(window.size_.x, window.size_.y);
    std::vector<Uint8> px((std::size_t)size_.x * size_.y * 4);
    glReadPixels(0, 0, (int)size_.x, (int)size_.y, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)size_.x, (int)size_.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    applyTexParams(id_, true, false);
}
Image Texture::copyToImage() const {
    Image img;
    std::vector<Uint8> px((std::size_t)size_.x * size_.y * 4, 0);
    if (id_) {
        // via FBO temporal para leer cualquier textura
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, id_, 0);
        glReadPixels(0, 0, (int)size_.x, (int)size_.y, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
    }
    img.create(size_.x, size_.y, px.data());
    img.flipVertically();   // readpixels sale desde abajo; Image es desde arriba
    return img;
}
void Texture::setSmooth(bool s) { smooth_ = s; if (id_) applyTexParams(id_, smooth_, repeated_); }
void Texture::setRepeated(bool r) { repeated_ = r; if (id_) applyTexParams(id_, smooth_, repeated_); }
void Texture::bind(const Texture* t) {
    glBindTexture(GL_TEXTURE_2D, t ? t->id_ : 0);
}

// ==================================================================== dibujo 2D
// El estado 2D (ortho origen arriba-izquierda) lo pone pushGLStates o
// RenderTexture::draw. Aqui solo se emiten quads inmediatos.
struct ShimGL {
    static void quad(float x, float y, float w, float h, const Color& c,
                     const Texture* tex, float u0, float v0, float u1, float v1) {
        if (tex && tex->glId()) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex->glId()); }
        else glDisable(GL_TEXTURE_2D);
        glColor4ub(c.r, c.g, c.b, c.a);
        glBegin(GL_QUADS);
        glTexCoord2f(u0, v0); glVertex2f(x, y);
        glTexCoord2f(u1, v0); glVertex2f(x + w, y);
        glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
        glTexCoord2f(u0, v1); glVertex2f(x, y + h);
        glEnd();
    }
};

void Sprite::setTexture(const Texture& t) {
    texture_ = &t;
    rect_ = IntRect(0, 0, (int)t.getSize().x, (int)t.getSize().y);
}
void Sprite::draw(RenderTarget&, const RenderStates&) const {
    if (!texture_ || !texture_->glId()) return;
    float tw = (float)texture_->getSize().x, th = (float)texture_->getSize().y;
    if (tw == 0 || th == 0) return;
    // v=0 arriba (estilo SFML). Rect SFML: origen arriba-izquierda.
    float u0 = rect_.left / tw, u1 = (rect_.left + rect_.width) / tw;
    float v0 = rect_.top / th, v1 = (rect_.top + rect_.height) / th;
    ShimGL::quad(pos_.x, pos_.y, rect_.width * scale_.x, rect_.height * scale_.y,
                 color_, texture_, u0, v0, u1, v1);
}
void RectangleShape::draw(RenderTarget&, const RenderStates&) const {
    if (fill_.a > 0)
        ShimGL::quad(pos_.x, pos_.y, size_.x, size_.y, fill_, nullptr, 0, 0, 0, 0);
    float t = thickness_;
    if (t > 0 && outline_.a > 0) {
        // marco por fuera del rectangulo, como SFML
        ShimGL::quad(pos_.x - t, pos_.y - t, size_.x + 2 * t, t, outline_, nullptr, 0, 0, 0, 0);
        ShimGL::quad(pos_.x - t, pos_.y + size_.y, size_.x + 2 * t, t, outline_, nullptr, 0, 0, 0, 0);
        ShimGL::quad(pos_.x - t, pos_.y, t, size_.y, outline_, nullptr, 0, 0, 0, 0);
        ShimGL::quad(pos_.x + size_.x, pos_.y, t, size_.y, outline_, nullptr, 0, 0, 0, 0);
    }
}
void VertexArray::draw(RenderTarget&, const RenderStates& states) const {
    const Texture* tex = states.texture;
    if (tex && tex->glId()) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex->glId()); }
    else glDisable(GL_TEXTURE_2D);
    float tw = tex ? (float)tex->getSize().x : 1.f;
    float th = tex ? (float)tex->getSize().y : 1.f;
    GLenum mode = type_ == Quads ? GL_QUADS : type_ == Triangles ? GL_TRIANGLES :
                  type_ == TriangleStrip ? GL_TRIANGLE_STRIP : type_ == TriangleFan ? GL_TRIANGLE_FAN :
                  type_ == Lines ? GL_LINES : GL_POINTS;
    glBegin(mode);
    for (const Vertex& v : verts_) {
        glColor4ub(v.color.r, v.color.g, v.color.b, v.color.a);
        // texCoords SFML en pixeles desde arriba-izquierda
        float vv = v.texCoords.y / th;
        if (tex && tex->glNative()) vv = 1.f - vv;   // FBO: v=1 arriba
        glTexCoord2f(v.texCoords.x / tw, vv);
        glVertex2f(v.position.x, v.position.y);
    }
    glEnd();
}

// ==================================================================== fuente/texto
static FT_Library g_ft = nullptr;
static bool ensureFT() {
    if (!g_ft && FT_Init_FreeType(&g_ft) != 0) { g_ft = nullptr; return false; }
    return g_ft != nullptr;
}
Font::~Font() { if (face_) FT_Done_Face(face_); }
bool Font::loadFromFile(const std::string& filename) {
    if (!ensureFT()) return false;
    if (face_) { FT_Done_Face(face_); face_ = nullptr; }
    if (FT_New_Face(g_ft, filename.c_str(), 0, &face_) != 0) {
        std::fprintf(stderr, "[etr-shim] Font no carga: %s\n", filename.c_str());
        face_ = nullptr;
        return false;
    }
    path_ = filename;
    return true;
}

struct Glyph {
    unsigned int tex = 0;
    int w = 0, h = 0, bearingX = 0, bearingY = 0;
    float advance = 0;
};
static std::map<std::tuple<const Font*, unsigned int, char32_t>, Glyph> g_glyphs;

static const Glyph& getGlyph(const Font* font, unsigned int size, char32_t cp) {
    auto key = std::make_tuple(font, size, cp);
    auto it = g_glyphs.find(key);
    if (it != g_glyphs.end()) return it->second;
    Glyph g;
    if (font && font->face()) {
        FT_Face face = font->face();
        FT_Set_Pixel_Sizes(face, 0, size);
        if (FT_Load_Char(face, cp, FT_LOAD_RENDER) == 0) {
            FT_GlyphSlot slot = face->glyph;
            g.w = (int)slot->bitmap.width;
            g.h = (int)slot->bitmap.rows;
            g.bearingX = slot->bitmap_left;
            g.bearingY = slot->bitmap_top;
            g.advance = slot->advance.x / 64.f;
            if (g.w > 0 && g.h > 0) {
                std::vector<Uint8> rgba((std::size_t)g.w * g.h * 4);
                for (int y = 0; y < g.h; y++)
                    for (int x = 0; x < g.w; x++) {
                        Uint8 a = slot->bitmap.buffer[y * slot->bitmap.pitch + x];
                        Uint8* p = &rgba[((std::size_t)y * g.w + x) * 4];
                        p[0] = p[1] = p[2] = 255; p[3] = a;
                    }
                glGenTextures(1, &g.tex);
                glBindTexture(GL_TEXTURE_2D, g.tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g.w, g.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
        }
    }
    if (g.advance == 0) g.advance = size * 0.5f;
    return g_glyphs.emplace(key, g).first->second;
}
static float textWidth(const Font* font, unsigned int size, const String& s, std::size_t upto) {
    float w = 0;
    std::size_t n = std::min(upto, s.getSize());
    for (std::size_t i = 0; i < n; i++) {
        if (s[i] == U'\n') continue;
        w += getGlyph(font, size, s[i]).advance;
    }
    return w;
}
FloatRect Text::getLocalBounds() const {
    float w = textWidth(font_, size_, string_, string_.getSize());
    return FloatRect(0, 0, w, (float)size_);
}
Vector2f Text::findCharacterPos(std::size_t index) const {
    return Vector2f(pos_.x + textWidth(font_, size_, string_, index), pos_.y);
}
void Text::draw(RenderTarget&, const RenderStates&) const {
    if (!font_ || !font_->face_) return;
    FT_Face face = font_->face_;
    FT_Set_Pixel_Sizes(face, 0, size_);
    float ascent = face->size->metrics.ascender / 64.f;
    float x = pos_.x;
    float baseline = pos_.y + ascent;
    for (std::size_t i = 0; i < string_.getSize(); i++) {
        char32_t cp = string_[i];
        if (cp == U'\n') { x = pos_.x; baseline += size_ * 1.2f; continue; }
        const Glyph& g = getGlyph(font_, size_, cp);
        if (g.tex) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, g.tex);
            glColor4ub(fill_.r, fill_.g, fill_.b, fill_.a);
            float gx = x + g.bearingX, gy = baseline - g.bearingY;
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0); glVertex2f(gx, gy);
            glTexCoord2f(1, 0); glVertex2f(gx + g.w, gy);
            glTexCoord2f(1, 1); glVertex2f(gx + g.w, gy + g.h);
            glTexCoord2f(0, 1); glVertex2f(gx, gy + g.h);
            glEnd();
        }
        x += g.advance;
    }
}

// ==================================================================== ventana + entrada
// Mapeo de mando (SDL GameController -> teclas que el juego ya entiende):
//   cruceta = flechas (menus y direccion/freno/remo en carrera)
//   stick izq = eje X/Y (direccion analogica, remo/freno) + flechas en menus
//   A rotulado (este) = SDL B -> Espacio+Return+Enter (confirmar/salto)
//   B rotulado (sur) = SDL A -> Escape (atras / abortar carrera)
//   X rotulado (norte) = SDL Y -> T (truco); Y rotulado (oeste) = SDL X -> camara
//   OJO H700/Knulli: SDL nombra por posicion Xbox (A=sur,B=este,X=oeste,Y=norte)
//   y la RG40XX rotula Nintendo. Sin este intercambio, A en Regist = Escape
//   y el juego salia limpio (code 0) al dar a entrar (log de hardware 2026-12-14).
//   R1 = flecha izq, L1... ver tabla; R2 = arriba (remo), L2 = abajo (freno)
//   Start = P (pausa)   Select+Start = salir
static std::vector<SDL_GameController*> g_controllers;
static bool g_selectHeld = false, g_startHeld = false;
static int g_cameraIdx = 1;   // 1=FOLLOW

static void pushKey(Keyboard::Key k, bool pressed) {
    Event e;
    e.type = pressed ? Event::KeyPressed : Event::KeyReleased;
    e.key.code = k;
    e.key.alt = e.key.control = e.key.shift = e.key.system = false;
    g_eventQueue.push_back(e);
}
static void pushAxis(Joystick::Axis axis, float position) {
    Event e;
    e.type = Event::JoystickMoved;
    e.joystickMove.joystickId = 0;
    e.joystickMove.axis = axis;
    e.joystickMove.position = position;
    g_eventQueue.push_back(e);
}

static void openControllers() {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* c = SDL_GameControllerOpen(i);
            if (c) {
                g_controllers.push_back(c);
                std::fprintf(stderr, "[etr-shim] mando: %s\n", SDL_GameControllerName(c));
            }
        }
    }
    if (g_controllers.empty())
        std::fprintf(stderr, "[etr-shim] sin mando GameController (%d joysticks)\n", SDL_NumJoysticks());
}

static void onControllerButton(Uint8 button, bool pressed) {
    using K = Keyboard;
    switch (button) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  pushKey(K::Left, pressed); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: pushKey(K::Right, pressed); break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:    pushKey(K::Up, pressed); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  pushKey(K::Down, pressed); break;
        case SDL_CONTROLLER_BUTTON_B:  // A rotulado (este): confirmar/salto
            if (pressed) std::fprintf(stderr, "[etr] boton A (SDL B) confirmar\n");
            pushKey(K::Space, pressed);
            pushKey(K::Return, pressed);
            pushKey(K::Enter, pressed);
            break;
        case SDL_CONTROLLER_BUTTON_A:  // B rotulado (sur): atras
            if (pressed) std::fprintf(stderr, "[etr] boton B (SDL A) atras/escape\n");
            pushKey(K::Escape, pressed); break;
        case SDL_CONTROLLER_BUTTON_Y: pushKey(K::T, pressed); break;  // X rotulado
        case SDL_CONTROLLER_BUTTON_X: {  // Y rotulado: camara
            static const K::Key cams[3] = {K::Num1, K::Num2, K::Num3};
            if (pressed) g_cameraIdx = (g_cameraIdx + 1) % 3;
            pushKey(cams[g_cameraIdx], pressed);
            break;
        }
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  pushKey(K::Left, pressed); break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: pushKey(K::Right, pressed); break;
        case SDL_CONTROLLER_BUTTON_START:
            g_startHeld = pressed;
            if (pressed && g_selectHeld) { std::fprintf(stderr, "[etr] salir: Select+Start\n"); Event e; e.type = Event::Closed; g_eventQueue.push_back(e); }
            else pushKey(K::P, pressed);
            break;
        case SDL_CONTROLLER_BUTTON_BACK:
            g_selectHeld = pressed;
            if (pressed && g_startHeld) { std::fprintf(stderr, "[etr] salir: Select+Start\n"); Event e; e.type = Event::Closed; g_eventQueue.push_back(e); }
            break;
        default: break;
    }
}

// estado para flechas por stick/gatillos (histeresis)
struct AxisKey { bool active = false; };
static AxisKey g_stickL, g_stickR, g_stickU, g_stickD, g_trigL, g_trigR;
static void axisKey(AxisKey& st, bool on, Keyboard::Key k) {
    if (on && !st.active) { st.active = true; pushKey(k, true); }
    else if (!on && st.active) { st.active = false; pushKey(k, false); }
}
static float g_lastAxisX = 0, g_lastAxisY = 0;
static void onControllerAxis(Uint8 axis, Sint16 value) {
    float v = value / 32767.f;
    if (axis == SDL_CONTROLLER_AXIS_LEFTX) {
        if (std::fabs(v * 100.f - g_lastAxisX) > 2.f) { g_lastAxisX = v * 100.f; pushAxis(Joystick::X, g_lastAxisX); }
        axisKey(g_stickL, v < -0.55f, Keyboard::Left);
        axisKey(g_stickR, v > 0.55f, Keyboard::Right);
    } else if (axis == SDL_CONTROLLER_AXIS_LEFTY) {
        if (std::fabs(v * 100.f - g_lastAxisY) > 2.f) { g_lastAxisY = v * 100.f; pushAxis(Joystick::Y, g_lastAxisY); }
        axisKey(g_stickU, v < -0.55f, Keyboard::Up);
        axisKey(g_stickD, v > 0.55f, Keyboard::Down);
    } else if (axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
        axisKey(g_trigL, v > 0.4f, Keyboard::Down);   // L2 freno
    } else if (axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        axisKey(g_trigR, v > 0.4f, Keyboard::Up);     // R2 remo/acelerar
    }
}

// --- autotest: ETR_AUTOTEST="frame:tecla,frame:tecla+..." inyecta teclas
//     y ETR_SHOT="frame:/ruta.png,..." guarda capturas. Solo para pruebas.
struct AutoKey { long frame; Keyboard::Key key; bool pressed; };
static std::vector<AutoKey> g_autoKeys;
struct AutoPad { long frame; Uint8 button; bool pressed; };
static std::vector<AutoPad> g_autoPad;
static std::vector<std::pair<long, std::string>> g_autoShots;
static long g_frame = 0;
static bool g_autoParsed = false;
static Keyboard::Key keyByName(const std::string& n) {
    using K = Keyboard;
    if (n == "return") return K::Return;
    if (n == "escape") return K::Escape;
    if (n == "space") return K::Space;
    if (n == "up") return K::Up;
    if (n == "down") return K::Down;
    if (n == "left") return K::Left;
    if (n == "right") return K::Right;
    if (n == "p") return K::P;
    if (n == "t") return K::T;
    if (n == "a") return K::A;
    if (n == "quit") return K::Unknown;
    return K::Unknown;
}
static void parseAutotest() {
    if (g_autoParsed) return;
    g_autoParsed = true;
    const char* spec = std::getenv("ETR_AUTOTEST");
    if (spec) {
        std::string s = spec;
        std::size_t i = 0;
        while (i < s.size()) {
            std::size_t comma = s.find(',', i);
            std::string item = s.substr(i, comma == std::string::npos ? std::string::npos : comma - i);
            std::size_t colon = item.find(':');
            if (colon != std::string::npos) {
                long frame = std::atol(item.c_str());
                std::string rest = item.substr(colon + 1);
                bool pressed = true;
                if (!rest.empty() && rest[0] == '-') { pressed = false; rest = rest.substr(1); }
                else if (!rest.empty() && rest[0] == '+') { rest = rest.substr(1); }
                g_autoKeys.push_back({frame, keyByName(rest), pressed});
            }
            if (comma == std::string::npos) break;
            i = comma + 1;
        }
    }
    // ETR_AUTOTEST_PAD="frame:+a,frame:-a,..." botones de mando emulados
    // (a,b,x,y,up,down,left,right,start,select,l1,r1): prueba el mapeo
    // sin mando fisico, por el mismo camino que SDL_CONTROLLERBUTTON*.
    const char* pad = std::getenv("ETR_AUTOTEST_PAD");
    if (pad) {
        std::string s = pad;
        std::size_t i = 0;
        while (i < s.size()) {
            std::size_t comma = s.find(',', i);
            std::string item = s.substr(i, comma == std::string::npos ? std::string::npos : comma - i);
            std::size_t colon = item.find(':');
            if (colon != std::string::npos) {
                long frame = std::atol(item.c_str());
                std::string rest = item.substr(colon + 1);
                bool pressed = true;
                if (!rest.empty() && rest[0] == '-') { pressed = false; rest = rest.substr(1); }
                else if (!rest.empty() && rest[0] == '+') { rest = rest.substr(1); }
                int btn = -1;
                if (rest == "a") btn = SDL_CONTROLLER_BUTTON_B;       // A rotulado
                else if (rest == "b") btn = SDL_CONTROLLER_BUTTON_A;  // B rotulado
                else if (rest == "x") btn = SDL_CONTROLLER_BUTTON_Y;  // X rotulado
                else if (rest == "y") btn = SDL_CONTROLLER_BUTTON_X;  // Y rotulado
                else if (rest == "up") btn = SDL_CONTROLLER_BUTTON_DPAD_UP;
                else if (rest == "down") btn = SDL_CONTROLLER_BUTTON_DPAD_DOWN;
                else if (rest == "left") btn = SDL_CONTROLLER_BUTTON_DPAD_LEFT;
                else if (rest == "right") btn = SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
                else if (rest == "start") btn = SDL_CONTROLLER_BUTTON_START;
                else if (rest == "select") btn = SDL_CONTROLLER_BUTTON_BACK;
                else if (rest == "l1") btn = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
                else if (rest == "r1") btn = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
                if (btn >= 0) g_autoPad.push_back({frame, (Uint8)btn, pressed});
            }
            if (comma == std::string::npos) break;
            i = comma + 1;
        }
    }
    const char* shots = std::getenv("ETR_SHOT");
    if (shots) {
        std::string s = shots;
        std::size_t i = 0;
        while (i < s.size()) {
            std::size_t comma = s.find(',', i);
            std::string item = s.substr(i, comma == std::string::npos ? std::string::npos : comma - i);
            std::size_t colon = item.find(':');
            if (colon != std::string::npos)
                g_autoShots.push_back({std::atol(item.c_str()), item.substr(colon + 1)});
            if (comma == std::string::npos) break;
            i = comma + 1;
        }
    }
}

Window::~Window() { close(); }
void Window::create(VideoMode mode, const std::string& title, Uint32 style, const ContextSettings& ctx) {
    ensureSDLVideo();
    parseAutotest();
    unsigned int w = mode.width, h = mode.height;
    if (envFlag("ETR_FORCE_640")) { w = 640; h = 480; }
    if (win_) { SDL_GL_DeleteContext(glctx_); SDL_DestroyWindow(win_); win_ = nullptr; glctx_ = nullptr; }
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    // el juego pasa bpp (32) como depthBits a SFML; limitar a 24
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, ctx.depthBits && ctx.depthBits <= 24 ? (int)ctx.depthBits : 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, (int)ctx.stencilBits);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    bool fullscreen = (style & Style::Fullscreen) != 0 || envFlag("ETR_FORCE_640");
    if (fullscreen && !envFlag("ETR_WINDOWED")) flags |= SDL_WINDOW_FULLSCREEN;
    win_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                            (int)w, (int)h, flags);
    if (!win_) {
        std::fprintf(stderr, "[etr-shim] SDL_CreateWindow: %s\n", SDL_GetError());
        return;
    }
    glctx_ = SDL_GL_CreateContext(win_);
    if (!glctx_) {
        std::fprintf(stderr, "[etr-shim] SDL_GL_CreateContext: %s\n", SDL_GetError());
        return;
    }
    SDL_GL_MakeCurrent(win_, glctx_);
    SDL_GL_SetSwapInterval(1);
    int dw, dh;
    SDL_GL_GetDrawableSize(win_, &dw, &dh);
    size_ = Vector2u((unsigned)dw, (unsigned)dh);
    g_windowSize = size_;
    g_glAlive = true;
    g_mousePos = Vector2i((int)size_.x / 2, (int)size_.y / 2);
    SDL_StartTextInput();
    if (g_controllers.empty()) openControllers();
    std::fprintf(stderr, "[etr-shim] ventana %ux%u driver=%s GL=%s\n", size_.x, size_.y,
                 SDL_GetCurrentVideoDriver(),
                 (const char*)glGetString(GL_VERSION));
    lastSwap_ = std::chrono::steady_clock::now();
}
void Window::close() {
    if (glctx_) { SDL_GL_DeleteContext(glctx_); glctx_ = nullptr; }
    if (win_) { SDL_DestroyWindow(win_); win_ = nullptr; }
    g_glAlive = false;
}
void Window::setMouseCursorVisible(bool visible) { SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE); }

bool Window::pollEvent(Event& event) {
    if (!g_eventQueue.empty()) {
        event = g_eventQueue.front();
        g_eventQueue.pop_front();
        return true;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
            case SDL_QUIT: {
                std::fprintf(stderr, "[etr] salir: SDL_QUIT\n");
                Event e; e.type = Event::Closed; g_eventQueue.push_back(e); break;
            }
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                if (ev.key.repeat && !keyRepeat_) break;
                Keyboard::Key k = fromScancode(ev.key.keysym.scancode);
                if (k != Keyboard::Unknown) pushKey(k, ev.type == SDL_KEYDOWN);
                break;
            }
            case SDL_TEXTINPUT: {
                String s = String::fromUtf8(ev.text.text, ev.text.text + std::strlen(ev.text.text));
                if (s.getSize() > 0) {
                    Event e; e.type = Event::TextEntered; e.text.unicode = (Uint32)s[0];
                    g_eventQueue.push_back(e);
                }
                break;
            }
            case SDL_MOUSEMOTION: {
                g_mousePos = Vector2i(ev.motion.x, ev.motion.y);
                Event e; e.type = Event::MouseMoved; e.mouseMove.x = ev.motion.x; e.mouseMove.y = ev.motion.y;
                g_eventQueue.push_back(e);
                break;
            }
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP: {
                Event e;
                e.type = ev.type == SDL_MOUSEBUTTONDOWN ? Event::MouseButtonPressed : Event::MouseButtonReleased;
                e.mouseButton.button = ev.button.button == SDL_BUTTON_LEFT ? Mouse::Left :
                                       ev.button.button == SDL_BUTTON_RIGHT ? Mouse::Right : Mouse::Middle;
                e.mouseButton.x = ev.button.x; e.mouseButton.y = ev.button.y;
                g_eventQueue.push_back(e);
                break;
            }
            case SDL_CONTROLLERBUTTONDOWN: onControllerButton(ev.cbutton.button, true); break;
            case SDL_CONTROLLERBUTTONUP:   onControllerButton(ev.cbutton.button, false); break;
            case SDL_CONTROLLERAXISMOTION: onControllerAxis(ev.caxis.axis, ev.caxis.value); break;
            case SDL_CONTROLLERDEVICEADDED: openControllers(); break;
            case SDL_WINDOWEVENT:
                if (ev.window.event == SDL_WINDOWEVENT_RESIZED) {
                    int dw, dh;
                    SDL_GL_GetDrawableSize(win_, &dw, &dh);
                    if ((unsigned)dw != size_.x || (unsigned)dh != size_.y) {
                        Event e; e.type = Event::Resized;
                        e.size.width = (unsigned)dw; e.size.height = (unsigned)dh;
                        g_eventQueue.push_back(e);
                    }
                }
                break;
            default: break;
        }
        if (!g_eventQueue.empty()) {
            event = g_eventQueue.front();
            g_eventQueue.pop_front();
            return true;
        }
    }
    return false;
}

void Window::display() {
    // autotest: inyectar teclas y capturas por numero de frame
    for (const AutoKey& ak : g_autoKeys) {
        if (ak.frame == g_frame) {
            if (ak.key == Keyboard::Unknown) {
                Event e; e.type = Event::Closed; g_eventQueue.push_back(e);
            } else pushKey(ak.key, ak.pressed);
        }
    }
    for (const AutoPad& ap : g_autoPad)
        if (ap.frame == g_frame) onControllerButton(ap.button, ap.pressed);
    for (const auto& shot : g_autoShots) {
        if (shot.first == g_frame && win_) {
            std::vector<Uint8> px((std::size_t)size_.x * size_.y * 4);
            glReadPixels(0, 0, (int)size_.x, (int)size_.y, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            Image img;
            img.create(size_.x, size_.y, px.data());
            img.flipVertically();
            img.saveToFile(shot.second);
            std::fprintf(stderr, "[etr-shim] captura frame %ld -> %s\n", g_frame, shot.second.c_str());
        }
    }
    g_frame++;
    if (win_) SDL_GL_SwapWindow(win_);
    if (framerateLimit_ > 0) {
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - lastSwap_).count();
        float target = 1.f / framerateLimit_;
        if (elapsed < target) SDL_Delay((Uint32)((target - elapsed) * 1000.f));
        lastSwap_ = std::chrono::steady_clock::now();
    }
}

// ==================================================================== RenderWindow / RenderTexture
void RenderWindow::clear(const Color& c) {
    glClearColor(c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}
static void setup2D(unsigned int w, unsigned int h) {
    glViewport(0, 0, (int)w, (int)h);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);   // origen arriba-izquierda, como SFML
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_GEN_S);
    glDisable(GL_TEXTURE_GEN_T);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
}
static void restore2D() {
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}
void RenderWindow::pushGLStates() {
    setup2D(size_.x, size_.y);
    glStateDepth_++;
}
void RenderWindow::popGLStates() {
    if (glStateDepth_ > 0) { restore2D(); glStateDepth_--; }
}

RenderTexture::~RenderTexture() {
    if (fbo_ && g_glAlive) glDeleteFramebuffers(1, &fbo_);
}
bool RenderTexture::create(unsigned int w, unsigned int h) {
    texture_.create(w, h);
    texture_.setGlNative(true);
    if (!fbo_) glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_.glId(), 0);
    ok_ = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!ok_) std::fprintf(stderr, "[etr-shim] RenderTexture FBO incompleto\n");
    return ok_;
}
void RenderTexture::clear(const Color& c) {
    if (!ok_) return;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, (int)texture_.getSize().x, (int)texture_.getSize().y);
    glClearColor(c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f);
    glClear(GL_COLOR_BUFFER_BIT);
    setup2D(texture_.getSize().x, texture_.getSize().y);
}
void RenderTexture::draw(const Drawable& d, const RenderStates& s) {
    if (!ok_) return;
    d.draw(*this, s);
}
void RenderTexture::display() {
    if (!ok_) return;
    restore2D();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, (int)g_windowSize.x, (int)g_windowSize.y);
}

// ==================================================================== audio
// Mezclador propio sobre SDL2: musica OGG en streaming (stb_vorbis) y
// efectos WAV en memoria. Sin SDL_mixer y su cadena de dependencias.
struct ShimAudio {
    SDL_AudioDeviceID dev = 0;
    bool tried = false;
    Music* music = nullptr;
    std::vector<Sound*> sounds;

    static ShimAudio& get() { static ShimAudio a; return a; }
    bool ensure() {
        if (dev) return true;
        if (tried) return false;
        tried = true;
        if (envFlag("ETR_AUDIO_OFF")) { std::fprintf(stderr, "[etr-shim] audio desactivado\n"); return false; }
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            std::fprintf(stderr, "[etr-shim] SDL audio: %s; reintento alsa\n", SDL_GetError());
            SDL_setenv("SDL_AUDIODRIVER", "alsa", 1);
            if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
                std::fprintf(stderr, "[etr-shim] SDL audio alsa: %s; reintento dummy\n", SDL_GetError());
                SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
                if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
                    std::fprintf(stderr, "[etr-shim] SDL audio dummy: %s (sin sonido)\n", SDL_GetError());
                    return false;
                }
            }
        }
        SDL_AudioSpec want{}, have{};
        want.freq = 44100;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 2048;
        want.callback = &ShimAudio::callback;
        want.userdata = this;
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!dev) {
            std::fprintf(stderr, "[etr-shim] SDL_OpenAudioDevice: %s; reintento dummy\n", SDL_GetError());
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)
                dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
            if (!dev) {
                std::fprintf(stderr, "[etr-shim] SDL_OpenAudioDevice dummy: %s (sin sonido)\n", SDL_GetError());
                return false;
            }
        }
        std::fprintf(stderr, "[etr-shim] audio %d Hz %d canales driver=%s\n",
                     have.freq, have.channels, SDL_GetCurrentAudioDriver());
        SDL_PauseAudioDevice(dev, 0);
        return true;
    }
    static void callback(void* userdata, Uint8* stream, int len) {
        ShimAudio* a = (ShimAudio*)userdata;
        std::memset(stream, 0, len);
        Sint16* out = (Sint16*)stream;
        int frames = len / 4;
        // musica
        if (a->music && a->music->playing_ && a->music->vorbis_) {
            Music* m = a->music;
            std::vector<float> buf((std::size_t)frames * 2);
            int got = 0;
            while (got < frames) {
                int n = stb_vorbis_get_samples_float_interleaved(
                    (stb_vorbis*)m->vorbis_, 2, buf.data() + (std::size_t)got * 2, (frames - got) * 2);
                if (n <= 0) {
                    if (m->loop_) { stb_vorbis_seek_start((stb_vorbis*)m->vorbis_); continue; }
                    m->playing_ = false;
                    break;
                }
                got += n;
            }
            float vol = m->volume_ / 100.f;
            for (int i = 0; i < got * 2; i++) {
                int v = out[i] + (int)(buf[i] * 32767.f * vol);
                out[i] = (Sint16)std::max(-32768, std::min(32767, v));
            }
        }
        // efectos
        for (Sound* s : a->sounds) {
            if (!s->playing_ || !s->buffer_ || s->buffer_->data_.empty()) continue;
            const Sint16* src = (const Sint16*)s->buffer_->data_.data();
            std::size_t total = s->buffer_->data_.size() / 2;   // muestras (L+R)
            float vol = s->volume_ / 100.f;
            for (int i = 0; i < frames; i++) {
                if (s->pos_ >= total) {
                    if (s->loop_) s->pos_ = 0;
                    else { s->playing_ = false; break; }
                }
                for (int ch = 0; ch < 2; ch++) {
                    int v = out[i * 2 + ch] + (int)(src[s->pos_ + ch] * vol);
                    out[i * 2 + ch] = (Sint16)std::max(-32768, std::min(32767, v));
                }
                s->pos_ += 2;
            }
        }
    }
    void lock() { if (dev) SDL_LockAudioDevice(dev); }
    void unlock() { if (dev) SDL_UnlockAudioDevice(dev); }
};

bool SoundBuffer::loadFromFile(const std::string& filename) {
    SDL_AudioSpec spec{};
    Uint8* buf = nullptr;
    Uint32 len = 0;
    if (!SDL_LoadWAV(filename.c_str(), &spec, &buf, &len)) {
        std::fprintf(stderr, "[etr-shim] Sound no carga: %s (%s)\n", filename.c_str(), SDL_GetError());
        return false;
    }
    SDL_AudioCVT cvt;
    int rc = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                               AUDIO_S16SYS, 2, 44100);
    if (rc < 0) { SDL_FreeWAV(buf); return false; }
    cvt.buf = (Uint8*)SDL_malloc(len * cvt.len_mult);
    std::memcpy(cvt.buf, buf, len);
    cvt.len = (int)len;
    SDL_FreeWAV(buf);
    if (SDL_ConvertAudio(&cvt) != 0) { SDL_free(cvt.buf); return false; }
    data_.assign(cvt.buf, cvt.buf + cvt.len_cvt);
    SDL_free(cvt.buf);
    return true;
}
Sound::~Sound() {
    ShimAudio& a = ShimAudio::get();
    a.lock();
    a.sounds.erase(std::remove(a.sounds.begin(), a.sounds.end(), this), a.sounds.end());
    a.unlock();
}
void Sound::play() {
    ShimAudio& a = ShimAudio::get();
    if (!a.ensure()) { playing_ = false; return; }
    a.lock();
    if (std::find(a.sounds.begin(), a.sounds.end(), this) == a.sounds.end())
        a.sounds.push_back(this);
    pos_ = 0;
    playing_ = true;
    a.unlock();
}
void Sound::stop() {
    ShimAudio& a = ShimAudio::get();
    a.lock();
    playing_ = false;
    pos_ = 0;
    a.unlock();
}
bool Music::openFromFile(const std::string& filename) {
    path_ = filename;
    int err = 0;
    vorbis_ = stb_vorbis_open_filename(filename.c_str(), &err, nullptr);
    if (!vorbis_) {
        std::fprintf(stderr, "[etr-shim] Music no carga: %s (err %d)\n", filename.c_str(), err);
        return false;
    }
    return true;
}
Music::~Music() {
    stop();
    if (vorbis_) { stb_vorbis_close((stb_vorbis*)vorbis_); vorbis_ = nullptr; }
}
void Music::play() {
    ShimAudio& a = ShimAudio::get();
    if (!vorbis_ || !a.ensure()) { playing_ = false; return; }
    a.lock();
    if (a.music && a.music != this) a.music->playing_ = false;
    stb_vorbis_seek_start((stb_vorbis*)vorbis_);
    a.music = this;
    playing_ = true;
    a.unlock();
}
void Music::stop() {
    ShimAudio& a = ShimAudio::get();
    a.lock();
    playing_ = false;
    if (a.music == this) a.music = nullptr;
    a.unlock();
}

} // namespace sf

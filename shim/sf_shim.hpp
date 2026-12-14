// sf_shim.hpp -- capa de compatibilidad minima con la API de SFML 2 que usa
// Extreme Tux Racer 0.8.4, implementada sobre SDL2 (ventana/eventos/mando,
// KMSDRM en consola), OpenGL clasico (gl4es en la RG40XX H), FreeType
// (texto), stb_image (PNG/JPG) y SDL2 audio + stb_vorbis (WAV/OGG).
//
// Motivo: SFML 2 en Linux solo crea ventana X11 y en Knulli/KMSDRM no hay
// X11. En vez de parchear SFML o migrar el juego a SFML 3, se sustituye la
// libreria por esta capa con la misma superficie de API que el juego usa
// (inventariada en BUILD.md). Porter: Smok. Licencia: como el juego, GPL-2+.
#ifndef SF_SHIM_HPP
#define SF_SHIM_HPP

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <chrono>

struct SDL_Window;
struct FT_FaceRec_;
typedef struct FT_FaceRec_* FT_Face;

namespace sf {

typedef std::int8_t   Int8;
typedef std::uint8_t  Uint8;
typedef std::int16_t  Int16;
typedef std::uint16_t Uint16;
typedef std::int32_t  Int32;
typedef std::uint32_t Uint32;
typedef std::int64_t  Int64;
typedef std::uint64_t Uint64;

// ------------------------------------------------------------------ vectores
template <typename T>
struct Vector2 {
    T x, y;
    Vector2() : x(0), y(0) {}
    Vector2(T x_, T y_) : x(x_), y(y_) {}
    template <typename U> explicit Vector2(const Vector2<U>& o) : x((T)o.x), y((T)o.y) {}
};
template <typename T>
struct Vector3 {
    T x, y, z;
    Vector3() : x(0), y(0), z(0) {}
    Vector3(T x_, T y_, T z_) : x(x_), y(y_), z(z_) {}
};
typedef Vector2<float>        Vector2f;
typedef Vector2<int>          Vector2i;
typedef Vector2<unsigned int> Vector2u;
typedef Vector3<float>        Vector3f;

template <typename T>
struct Rect {
    T left, top, width, height;
    Rect() : left(0), top(0), width(0), height(0) {}
    Rect(T l, T t, T w, T h) : left(l), top(t), width(w), height(h) {}
};
typedef Rect<int>   IntRect;
typedef Rect<float> FloatRect;

// ------------------------------------------------------------------ color
struct Color {
    Uint8 r, g, b, a;
    Color() : r(0), g(0), b(0), a(255) {}
    Color(Uint8 r_, Uint8 g_, Uint8 b_, Uint8 a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
    static const Color Black, White, Red, Green, Blue, Yellow, Magenta, Cyan, Transparent;
};

// ------------------------------------------------------------------ string
// Equivalente a sf::String: internamente UTF-32.
class String {
    std::u32string s;
public:
    String() {}
    String(char c) { s.push_back((char32_t)(unsigned char)c); }
    String(const char* utf8) { *this = fromUtf8(utf8, utf8 + (utf8 ? std::char_traits<char>::length(utf8) : 0)); }
    String(const std::string& utf8) { *this = fromUtf8(utf8.begin(), utf8.end()); }
    String(const std::u32string& u) : s(u) {}

    template <typename It>
    static String fromUtf8(It begin, It end) {
        String out;
        while (begin != end) {
            unsigned char c = (unsigned char)*begin++;
            char32_t cp;
            int extra;
            if (c < 0x80) { cp = c; extra = 0; }
            else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
            else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
            else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
            else { cp = 0xFFFD; extra = 0; }
            for (int i = 0; i < extra && begin != end; i++) {
                unsigned char cc = (unsigned char)*begin++;
                if ((cc & 0xC0) == 0x80) cp = (cp << 6) | (cc & 0x3F);
                else { cp = 0xFFFD; break; }
            }
            out.s.push_back(cp);
        }
        return out;
    }
    operator std::string() const { return toUtf8(); }
    std::size_t getSize() const { return s.size(); }
    bool isEmpty() const { return s.empty(); }
    char32_t operator[](std::size_t i) const { return s[i]; }
    const std::u32string& utf32() const { return s; }
    std::string toUtf8() const {
        std::string out;
        for (char32_t cp : s) {
            if (cp < 0x80) out += (char)cp;
            else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
            else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
            else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        }
        return out;
    }
    void insert(std::size_t pos, const String& o) { if (pos > s.size()) pos = s.size(); s.insert(pos, o.s); }
    void insert(std::size_t pos, char c) { insert(pos, String(c)); }
    void erase(std::size_t pos, std::size_t count = 1) { if (pos < s.size()) s.erase(pos, count); }
    String& operator+=(const String& o) { s += o.s; return *this; }
    String& operator+=(const char* o) { return *this += String(o); }
    String& operator+=(const std::string& o) { return *this += String(o); }
    String& operator+=(char c) { s.push_back((char32_t)(unsigned char)c); return *this; }
    bool operator==(const String& o) const { return s == o.s; }
    bool operator!=(const String& o) const { return s != o.s; }
};
inline String operator+(const String& a, const String& b) { String r = a; r += b; return r; }
inline String operator+(const String& a, const char* b) { String r = a; r += b; return r; }
inline String operator+(const String& a, const std::string& b) { String r = a; r += b; return r; }
inline String operator+(const String& a, char b) { String r = a; r += b; return r; }
inline String operator+(const char* a, const String& b) { String r(a); r += b; return r; }

// ------------------------------------------------------------------ tiempo
class Time {
    float sec;
public:
    Time() : sec(0) {}
    explicit Time(float s) : sec(s) {}
    float asSeconds() const { return sec; }
    Int32 asMilliseconds() const { return (Int32)(sec * 1000.f); }
};
class Clock {
    std::chrono::steady_clock::time_point start;
public:
    Clock() : start(std::chrono::steady_clock::now()) {}
    Time getElapsedTime() const {
        return Time(std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count());
    }
    Time restart() { Time t = getElapsedTime(); start = std::chrono::steady_clock::now(); return t; }
};

// ------------------------------------------------------------------ teclado/raton/mando
struct Keyboard {
    enum Key {
        Unknown = -1,
        A = 0, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
        Escape, LControl, LShift, LAlt, LSystem, RControl, RShift, RAlt, RSystem, Menu,
        LBracket, RBracket, Semicolon, Comma, Period, Quote, Slash, Backslash,
        Tilde, Equal, Hyphen, Dash = Hyphen, Space, Enter, BackSpace, Tab,
        PageUp, PageDown, End, Home, Insert, Delete,
        Add, Subtract, Multiply, Divide,
        Left, Right, Up, Down,
        Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
        F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15,
        Pause, Return, KeyCount
    };
    static bool isKeyPressed(Key key);
};
struct Mouse {
    enum Button { Left, Right, Middle, XButton1, XButton2, ButtonCount };
    static Vector2i getPosition();
    static bool isButtonPressed(Button b);
};
struct Joystick {
    enum Axis { X, Y, Z, R, U, V, PovX, PovY };
    enum { Count = 8, ButtonCount = 32, AxisCount = 8 };
    static bool isConnected(unsigned int id);
    static unsigned int getButtonCount(unsigned int id);
    static bool hasAxis(unsigned int id, Axis axis);
};

// ------------------------------------------------------------------ eventos
struct Event {
    enum EventType {
        Closed, Resized, LostFocus, GainedFocus, TextEntered,
        KeyPressed, KeyReleased, MouseWheelMoved, MouseWheelScrolled,
        MouseButtonPressed, MouseButtonReleased, MouseMoved,
        MouseEntered, MouseLeft,
        JoystickButtonPressed, JoystickButtonReleased, JoystickMoved,
        JoystickConnected, JoystickDisconnected,
        TouchBegan, TouchMoved, TouchEnded, SensorChanged, Count
    };
    struct SizeEvent { unsigned int width, height; };
    struct KeyEvent { Keyboard::Key code; bool alt, control, shift, system; };
    struct TextEvent { Uint32 unicode; };
    struct MouseMoveEvent { int x, y; };
    struct MouseButtonEvent { Mouse::Button button; int x, y; };
    struct JoystickMoveEvent { unsigned int joystickId; Joystick::Axis axis; float position; };
    struct JoystickButtonEvent { unsigned int joystickId; unsigned int button; };
    EventType type;
    union {
        SizeEvent size;
        KeyEvent key;
        TextEvent text;
        MouseMoveEvent mouseMove;
        MouseButtonEvent mouseButton;
        JoystickMoveEvent joystickMove;
        JoystickButtonEvent joystickButton;
    };
    Event() : type(Count) { size.width = size.height = 0; }
};

struct VideoMode {
    unsigned int width, height, bitsPerPixel;
    VideoMode() : width(0), height(0), bitsPerPixel(32) {}
    VideoMode(unsigned int w, unsigned int h, unsigned int bpp = 32)
        : width(w), height(h), bitsPerPixel(bpp) {}
    static VideoMode getDesktopMode();
};
struct Style {
    enum { None = 0, Titlebar = 1 << 0, Resize = 1 << 1, Close = 1 << 2, Fullscreen = 1 << 3, Default = Titlebar | Resize | Close };
};
struct ContextSettings {
    unsigned int depthBits, stencilBits, antialiasingLevel, majorVersion, minorVersion;
    ContextSettings(unsigned int depth = 0, unsigned int stencil = 0, unsigned int aa = 0,
                    unsigned int major = 1, unsigned int minor = 1)
        : depthBits(depth), stencilBits(stencil), antialiasingLevel(aa),
          majorVersion(major), minorVersion(minor) {}
};
struct Context {
    static void* getFunction(const char* name);
};

// ------------------------------------------------------------------ graficos
class Texture;
class RenderTarget;
enum BlendMode { BlendAlpha, BlendAdd, BlendMultiply, BlendNone };
enum PrimitiveType { Points, Lines, LineStrip, Triangles, TriangleStrip, TriangleFan, Quads };

struct RenderStates {
    BlendMode blendMode;
    const Texture* texture;
    RenderStates() : blendMode(BlendAlpha), texture(nullptr) {}
    RenderStates(BlendMode b) : blendMode(b), texture(nullptr) {}
    static const RenderStates Default;
};

class Drawable {
public:
    virtual ~Drawable() {}
    virtual void draw(RenderTarget& target, const RenderStates& states) const = 0;
};

class RenderTarget {
public:
    virtual ~RenderTarget() {}
    virtual Vector2u getSize() const = 0;
    void draw(const Drawable& d, const RenderStates& s = RenderStates::Default) { d.draw(*this, s); }
    // usado por el shim para saber el alto del destino (ortho 2D)
    virtual bool isRenderTexture() const { return false; }
};

class Image {
    Vector2u size_;
    std::vector<Uint8> pixels;
public:
    Image() {}
    bool loadFromFile(const std::string& filename);
    bool saveToFile(const std::string& filename) const;
    Vector2u getSize() const { return size_; }
    const Uint8* getPixelsPtr() const { return pixels.empty() ? nullptr : pixels.data(); }
    void flipVertically();
    void create(unsigned int w, unsigned int h, const Uint8* rgba);
};

class Texture {
    unsigned int id_;
    Vector2u size_;
    bool smooth_, repeated_;
    bool glNative_;   // textura FBO: v=1 arriba (las de fichero, estilo SFML: v=0 arriba)
    friend class Sprite;
    friend class RenderTexture;
    friend class Text;
    friend struct ShimGL;
public:
    Texture() : id_(0), smooth_(false), repeated_(false), glNative_(false) {}
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    bool loadFromFile(const std::string& filename);
    bool create(unsigned int w, unsigned int h);
    void update(const class Window& window);
    Image copyToImage() const;
    Vector2u getSize() const { return size_; }
    void setSmooth(bool s);
    void setRepeated(bool r);
    unsigned int glId() const { return id_; }
    bool glNative() const { return glNative_; }
    void setGlNative(bool n) { glNative_ = n; }
    static void bind(const Texture* t);
};

class Sprite : public Drawable {
    const Texture* texture_;
    IntRect rect_;
    Vector2f pos_, scale_;
    Color color_;
public:
    Sprite() : texture_(nullptr), scale_(1, 1), color_(255, 255, 255) {}
    explicit Sprite(const Texture& t) : Sprite() { setTexture(t); }
    void setTexture(const Texture& t);
    const Texture* getTexture() const { return texture_; }
    void setTextureRect(const IntRect& r) { rect_ = r; }
    IntRect getTextureRect() const { return rect_; }
    void setPosition(float x, float y) { pos_ = Vector2f(x, y); }
    void setPosition(const Vector2f& p) { pos_ = p; }
    Vector2f getPosition() const { return pos_; }
    void setScale(float x, float y) { scale_ = Vector2f(x, y); }
    void setColor(const Color& c) { color_ = c; }
    void draw(RenderTarget& target, const RenderStates& states) const override;
};

class RectangleShape : public Drawable {
    Vector2f size_, pos_;
    Color fill_, outline_;
    float thickness_;
public:
    RectangleShape() : thickness_(0), fill_(255, 255, 255), outline_(255, 255, 255) {}
    explicit RectangleShape(const Vector2f& s) : RectangleShape() { size_ = s; }
    void setSize(const Vector2f& s) { size_ = s; }
    void setPosition(float x, float y) { pos_ = Vector2f(x, y); }
    void setFillColor(const Color& c) { fill_ = c; }
    void setOutlineColor(const Color& c) { outline_ = c; }
    void setOutlineThickness(float t) { thickness_ = t; }
    void draw(RenderTarget& target, const RenderStates& states) const override;
};

class Font {
    FT_Face face_;
    std::string path_;
    friend class Text;
public:
    Font() : face_(nullptr) {}
    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;
    bool loadFromFile(const std::string& filename);
    bool ok() const { return face_ != nullptr; }
    FT_Face face() const { return face_; }
};

class Text : public Drawable {
    String string_;
    const Font* font_;
    unsigned int size_;
    Vector2f pos_;
    Color fill_, outline_;
public:
    Text() : font_(nullptr), size_(30), fill_(255, 255, 255), outline_(255, 255, 255) {}
    Text(const String& s, const Font& f, unsigned int size = 30) : Text() {
        string_ = s; font_ = &f; size_ = size;
    }
    void setString(const String& s) { string_ = s; }
    const String& getString() const { return string_; }
    void setFont(const Font& f) { font_ = &f; }
    void setCharacterSize(unsigned int s) { size_ = s; }
    void setPosition(float x, float y) { pos_ = Vector2f(x, y); }
    void setPosition(const Vector2f& p) { pos_ = p; }
    Vector2f getPosition() const { return pos_; }
    void setFillColor(const Color& c) { fill_ = c; }
    void setOutlineColor(const Color& c) { outline_ = c; }
    FloatRect getLocalBounds() const;
    FloatRect getGlobalBounds() const {
        FloatRect b = getLocalBounds();
        return FloatRect(b.left + pos_.x, b.top + pos_.y, b.width, b.height);
    }
    Vector2f findCharacterPos(std::size_t index) const;
    void draw(RenderTarget& target, const RenderStates& states) const override;
};

struct Vertex {
    Vector2f position;
    Color color;
    Vector2f texCoords;
    Vertex() : color(255, 255, 255) {}
    Vertex(const Vector2f& p) : position(p), color(255, 255, 255) {}
    Vertex(const Vector2f& p, const Color& c) : position(p), color(c) {}
    Vertex(const Vector2f& p, const Color& c, const Vector2f& t) : position(p), color(c), texCoords(t) {}
};
class VertexArray : public Drawable {
    PrimitiveType type_;
    std::vector<Vertex> verts_;
public:
    VertexArray() : type_(Points) {}
    VertexArray(PrimitiveType t, std::size_t n) : type_(t), verts_(n) {}
    Vertex& operator[](std::size_t i) { return verts_[i]; }
    const Vertex& operator[](std::size_t i) const { return verts_[i]; }
    void draw(RenderTarget& target, const RenderStates& states) const override;
};

class Window {
protected:
    SDL_Window* win_;
    void* glctx_;
    Vector2u size_;
    bool keyRepeat_;
    unsigned int framerateLimit_;
    std::chrono::steady_clock::time_point lastSwap_;
    friend class Texture;
public:
    Window() : win_(nullptr), glctx_(nullptr), keyRepeat_(true), framerateLimit_(0) {}
    virtual ~Window();
    void create(VideoMode mode, const std::string& title, Uint32 style = Style::Default,
                const ContextSettings& ctx = ContextSettings());
    void close();
    bool isOpen() const { return win_ != nullptr; }
    Vector2u getSize() const { return size_; }
    void setMouseCursorVisible(bool visible);
    void setKeyRepeatEnabled(bool repeat) { keyRepeat_ = repeat; }
    void setFramerateLimit(unsigned int limit) { framerateLimit_ = limit; }
    bool pollEvent(Event& event);
    void display();
    void* getSystemHandle() const { return nullptr; }
};

class RenderWindow : public Window, public RenderTarget {
    int glStateDepth_;
public:
    RenderWindow() : glStateDepth_(0) {}
    Vector2u getSize() const override { return size_; }
    void clear(const Color& c = Color(0, 0, 0));
    void pushGLStates();
    void popGLStates();
    using RenderTarget::draw;
};

class RenderTexture : public RenderTarget {
    Texture texture_;
    unsigned int fbo_;
    bool ok_;
public:
    RenderTexture() : fbo_(0), ok_(false) {}
    ~RenderTexture();
    bool create(unsigned int w, unsigned int h);
    Vector2u getSize() const override { return texture_.getSize(); }
    bool isRenderTexture() const override { return true; }
    void clear(const Color& c = Color(0, 0, 0));
    void display();
    const Texture& getTexture() const { return texture_; }
    using RenderTarget::draw;
    void draw(const Drawable& d, const RenderStates& s = RenderStates::Default);
};

// ------------------------------------------------------------------ audio
class SoundBuffer {
    std::vector<Uint8> data_;   // PCM S16 estereo 44100 ya convertido
    friend class Sound;
    friend struct ShimAudio;
public:
    bool loadFromFile(const std::string& filename);
};
class Sound {
    const SoundBuffer* buffer_;
    std::size_t pos_;
    float volume_;
    bool loop_, playing_;
    friend struct ShimAudio;
public:
    enum Status { Stopped, Paused, Playing };
    Sound() : buffer_(nullptr), pos_(0), volume_(100), loop_(false), playing_(false) {}
    ~Sound();
    void setBuffer(const SoundBuffer& b) { buffer_ = &b; }
    void setVolume(float v) { volume_ = v; }
    void setLoop(bool l) { loop_ = l; }
    bool getLoop() const { return loop_; }
    Status getStatus() const { return playing_ ? Playing : Stopped; }
    void play();
    void stop();
};
class Music {
    std::string path_;
    void* vorbis_;              // stb_vorbis*
    float volume_;
    bool loop_, playing_;
    friend struct ShimAudio;
public:
    Music() : vorbis_(nullptr), volume_(100), loop_(false), playing_(false) {}
    ~Music();
    bool openFromFile(const std::string& filename);
    void setVolume(float v) { volume_ = v; }
    void setLoop(bool l) { loop_ = l; }
    void play();
    void stop();
};

} // namespace sf
#endif

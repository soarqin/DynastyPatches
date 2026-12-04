#include "glsl_shader.h"
#include "shader_config.h"

#include <GL/gl.h>
#include <ctype.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* The Windows SDK exposes OpenGL 1.1. Load the shader functions from WGL. */
#define GL_VERTEX_SHADER          0x8B31
#define GL_FRAGMENT_SHADER        0x8B30
#define GL_COMPILE_STATUS         0x8B81
#define GL_LINK_STATUS            0x8B82
#define GL_CLAMP_TO_EDGE          0x812F
#define GL_BGRA                   0x80E1
#define GL_UNSIGNED_SHORT_5_6_5   0x8363
#define GL_UNSIGNED_SHORT_1_5_5_5_REV 0x8366

#define SHADER_GL_FUNCTIONS(X) \
    X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const char *const *, const GLint *)) \
    X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
    X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, (void)) \
    X(void, AttachShader, (GLuint, GLuint)) \
    X(void, LinkProgram, (GLuint)) \
    X(void, GetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
    X(void, DeleteProgram, (GLuint)) \
    X(void, UseProgram, (GLuint)) \
    X(GLint, GetUniformLocation, (GLuint, const char *)) \
    X(void, Uniform1i, (GLint, GLint)) \
    X(void, Uniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    X(GLint, GetAttribLocation, (GLuint, const char *)) \
    X(void, EnableVertexAttribArray, (GLuint)) \
    X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(void, VertexAttrib4f, (GLuint, GLfloat, GLfloat, GLfloat, GLfloat))

#define DECLARE_GL(type, name, args) static type (APIENTRY *gl##name) args;
SHADER_GL_FUNCTIONS(DECLARE_GL)
#undef DECLARE_GL

static const wchar_t kWindowClass[] = L"DynastyPatches.GlslOutput";
static HINSTANCE g_instance;
static wchar_t g_path[MAX_PATH], g_log_path[MAX_PATH];
static bool g_failed;

static struct {
    HWND window, parent;
    HDC dc;
    HGLRC context;
    LONG client_width, client_height;
    GLuint program;
    GLint input_size, texture_size, output_size, frame_count;
    int width, height;
    uint32_t frame;
    uint8_t *rows;
    size_t rows_capacity;
} g_gl;

typedef struct {
    HDC dc;
    HGLRC context;
} CurrentContext;

static bool ShaderError(const char *reason, const char *details) {
    g_failed = true;
    char path[3 * MAX_PATH] = "";
    WideCharToMultiByte(CP_UTF8, 0, g_path, -1, path, sizeof(path), NULL, NULL);
    char message[4096];
    _snprintf_s(message, sizeof(message), _TRUNCATE, "GLSL [%s] %s\r\n%s\r\n",
                path, reason, details ? details : "");
    OutputDebugStringA(message);
    if (*g_log_path) {
        HANDLE file = CreateFileW(g_log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written;
            WriteFile(file, message, (DWORD)strlen(message), &written, NULL);
            CloseHandle(file);
        }
    }
    return false;
}

bool ShaderLoadConfig(HINSTANCE instance, const wchar_t *ini_name) {
    g_failed = false;
    g_path[0] = L'\0';
    g_log_path[0] = L'\0';
    wchar_t ini[MAX_PATH];
    DWORD length = GetModuleFileNameW(instance, ini, ARRAYSIZE(ini));
    if (!length || length >= ARRAYSIZE(ini)) return false;
    wchar_t *name = wcsrchr(ini, L'\\');
    if (!name || wcscpy_s(name + 1, ARRAYSIZE(ini) - (size_t)(name + 1 - ini), ini_name) != 0 ||
        !ReadShaderPath(ini, g_path)) return false;

    wchar_t *extension = wcsrchr(name + 1, L'.');
    if (extension) {
        *extension = L'\0';
        swprintf_s(g_log_path, ARRAYSIZE(g_log_path), L"%ls.shader.log", ini);
    }
    g_instance = instance;
    return true;
}

static char *ReadShaderSource(void) {
    HANDLE file = CreateFileW(g_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER size;
    char *text = NULL;
    if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 2 * 1024 * 1024) {
        DWORD length = (DWORD)size.QuadPart;
        text = malloc(length + 1u);
        DWORD read;
        if (text && ReadFile(file, text, length, &read, NULL) && read == length &&
            !memchr(text, '\0', length)) {
            text[length] = '\0';
        } else {
            free(text);
            text = NULL;
        }
    }
    CloseHandle(file);
    return text;
}

static const char *AfterVersionLine(const char *text) {
    /* A #version directive may follow whitespace and comments. */
    for (;;) {
        while (isspace((unsigned char)*text)) ++text;
        if (strncmp(text, "//", 2) == 0) {
            text += strcspn(text, "\r\n");
        } else if (strncmp(text, "/*", 2) == 0) {
            text = strstr(text + 2, "*/");
            if (!text) return NULL;
            text += 2;
        } else {
            break;
        }
    }
    if (*text++ != '#') return NULL;
    while (*text == ' ' || *text == '\t') ++text;
    if (strncmp(text, "version", 7) != 0 || !isspace((unsigned char)text[7])) return NULL;
    return text + strcspn(text, "\r\n");
}

static GLuint CompileStage(GLenum type, const char *text) {
    const char *version_end = AfterVersionLine(text);
    const char *parts[] = {
        version_end ? text : "#version 130",
        type == GL_VERTEX_SHADER ? "\n#define VERTEX 1\n" : "\n#define FRAGMENT 1\n",
        version_end ? version_end : text,
    };
    GLint lengths[] = {
        version_end ? (GLint)(version_end - text) : -1, -1, -1,
    };
    GLuint shader = glCreateShader(type);
    if (!shader) {
        ShaderError("Cannot create the shader stage.", NULL);
        return 0;
    }
    glShaderSource(shader, ARRAYSIZE(parts), parts, lengths);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success) return shader;

    char log[2048] = "";
    glGetShaderInfoLog(shader, sizeof(log), NULL, log);
    ShaderError(type == GL_VERTEX_SHADER ? "Vertex shader compilation failed." :
                                           "Fragment shader compilation failed.", log);
    glDeleteShader(shader);
    return 0;
}

static GLuint BuildProgram(void) {
    char *file = ReadShaderSource();
    if (!file) {
        ShaderError("Cannot read the GLSL source. Use a text file of at most 2 MiB.", NULL);
        return 0;
    }
    const char *text = strncmp(file, "\xEF\xBB\xBF", 3) == 0 ? file + 3 : file;
    GLuint vertex = CompileStage(GL_VERTEX_SHADER, text);
    GLuint fragment = vertex ? CompileStage(GL_FRAGMENT_SHADER, text) : 0;
    free(file);

    GLuint program = fragment ? glCreateProgram() : 0;
    if (program) {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
    }
    if (vertex) glDeleteShader(vertex);
    if (fragment) glDeleteShader(fragment);
    if (!fragment) return 0;
    if (!program) {
        ShaderError("Cannot create the shader program.", NULL);
        return 0;
    }

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success) return program;
    char log[2048] = "";
    glGetProgramInfoLog(program, sizeof(log), NULL, log);
    ShaderError("Shader linking failed.", log);
    glDeleteProgram(program);
    return 0;
}

static PROC GlProc(const char *name) {
    PROC proc = wglGetProcAddress(name);
    uintptr_t address = (uintptr_t)proc;
    return address > 3 && address != UINTPTR_MAX ? proc : NULL;
}

static GLint Uniform(const char *name, const char *legacy_name) {
    GLint location = glGetUniformLocation(g_gl.program, name);
    return location >= 0 ? location : glGetUniformLocation(g_gl.program, legacy_name);
}

static void SetVertexAttribute(GLint location, const GLfloat *data) {
    if (location < 0) return;
    glVertexAttribPointer((GLuint)location, 2, GL_FLOAT, GL_FALSE, 0, data);
    glEnableVertexAttribArray((GLuint)location);
}

static bool InitShader(void) {
#define LOAD_GL(type, name, args) \
    { \
        PROC proc = GlProc("gl" #name); \
        if (!proc) return ShaderError("The OpenGL driver does not support GLSL.", NULL); \
        memcpy(&gl##name, &proc, sizeof(proc)); \
    }
    SHADER_GL_FUNCTIONS(LOAD_GL)
#undef LOAD_GL

    BOOL (WINAPI *swap_interval)(int);
    PROC proc = GlProc("wglSwapIntervalEXT");
    memcpy(&swap_interval, &proc, sizeof(proc));
    if (swap_interval) swap_interval(0);

    g_gl.program = BuildProgram();
    if (!g_gl.program) return false;
    glUseProgram(g_gl.program);

    static const GLfloat positions[] = {-1, 1, -1, -1, 1, 1, 1, -1};
    static const GLfloat tex_coords[] = {0, 0, 0, 1, 1, 0, 1, 1};
    GLint vertex = glGetAttribLocation(g_gl.program, "VertexCoord");
    if (vertex < 0) vertex = glGetAttribLocation(g_gl.program, "a_position");
    GLint tex_coord = glGetAttribLocation(g_gl.program, "TexCoord");
    if (tex_coord < 0) tex_coord = glGetAttribLocation(g_gl.program, "a_texCoord");
    SetVertexAttribute(vertex, positions);
    SetVertexAttribute(tex_coord, tex_coords);
    GLint color = glGetAttribLocation(g_gl.program, "COLOR");
    if (color < 0) color = glGetAttribLocation(g_gl.program, "Color");
    if (color >= 0) glVertexAttrib4f((GLuint)color, 1, 1, 1, 1);

    static const GLfloat identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    glUniformMatrix4fv(Uniform("MVPMatrix", "rubyMVPMatrix"), 1, GL_FALSE, identity);
    glUniform1i(Uniform("Texture", "rubyTexture"), 0);
    glUniform1i(Uniform("FrameDirection", "rubyFrameDirection"), 1);
    g_gl.frame_count = Uniform("FrameCount", "rubyFrameCount");
    g_gl.input_size = Uniform("InputSize", "rubyInputSize");
    g_gl.texture_size = Uniform("TextureSize", "rubyTextureSize");
    g_gl.output_size = Uniform("OutputSize", "rubyOutputSize");

    static const wchar_t bilinear[] = L"bilinear.glsl";
    size_t length = wcslen(g_path), suffix = ARRAYSIZE(bilinear) - 1;
    bool is_bilinear = length >= suffix &&
                       (length == suffix || g_path[length - suffix - 1] == L'\\' || g_path[length - suffix - 1] == L'/') &&
                       _wcsicmp(g_path + length - suffix, bilinear) == 0;
    GLint filter = is_bilinear ? GL_LINEAR : GL_NEAREST;
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    return glGetError() == GL_NO_ERROR || ShaderError("Cannot initialize the GLSL renderer.", NULL);
}

static LRESULT CALLBACK ShaderWindowProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_ERASEBKGND: return 1;
    case WM_DESTROY:
        if (window == g_gl.window) {
            if (g_gl.context) {
                if (wglGetCurrentContext() == g_gl.context) wglMakeCurrent(NULL, NULL);
                wglDeleteContext(g_gl.context);
            }
            if (g_gl.dc) ReleaseDC(window, g_gl.dc);
            free(g_gl.rows);
            ZeroMemory(&g_gl, sizeof(g_gl));
        }
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}

static bool CreateShaderWindow(HWND parent, const RECT *client) {
    WNDCLASSW klass = {
        .style = CS_OWNDC, .lpfnWndProc = ShaderWindowProc,
        .hInstance = g_instance, .lpszClassName = kWindowClass,
    };
    if (!RegisterClassW(&klass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    /* A separate DC keeps the game's DirectDraw and GDI pixel formats usable. */
    g_gl.window = CreateWindowExW(WS_EX_NOPARENTNOTIFY, kWindowClass, NULL,
                                 WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS,
                                 0, 0, client->right, client->bottom, parent, NULL, g_instance, NULL);
    if (!g_gl.window) return false;
    g_gl.parent = parent;
    g_gl.client_width = client->right;
    g_gl.client_height = client->bottom;
    g_gl.dc = GetDC(g_gl.window);
    PIXELFORMATDESCRIPTOR format = {
        .nSize = sizeof(format), .nVersion = 1,
        .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        .iPixelType = PFD_TYPE_RGBA, .cColorBits = 24, .iLayerType = PFD_MAIN_PLANE,
    };
    int index = g_gl.dc ? ChoosePixelFormat(g_gl.dc, &format) : 0;
    if (index && SetPixelFormat(g_gl.dc, index, &format)) g_gl.context = wglCreateContext(g_gl.dc);
    if (g_gl.context) return true;
    DestroyWindow(g_gl.window);
    return false;
}

void ShaderHide(void) {
    if (!g_gl.window) return;
    if (g_failed)
        DestroyWindow(g_gl.window);
    else if (GetWindowLongPtrW(g_gl.window, GWL_STYLE) & WS_VISIBLE)
        ShowWindow(g_gl.window, SW_HIDE);
}

static void RestoreContext(CurrentContext previous) {
    if (!wglMakeCurrent(previous.dc, previous.context)) wglMakeCurrent(NULL, NULL);
}

static bool BeginFrame(HWND window, RECT *client, CurrentContext *previous) {
    if (!*g_path || g_failed || !IsWindowVisible(window) || IsIconic(window) ||
        GetWindowThreadProcessId(window, NULL) != GetCurrentThreadId() ||
        !GetClientRect(window, client) || client->right <= 0 || client->bottom <= 0) return false;
    if (g_gl.window && g_gl.parent != window) DestroyWindow(g_gl.window);
    if (!g_gl.window && !CreateShaderWindow(window, client))
        return ShaderError("Cannot create the OpenGL output window.", NULL);
    if (g_gl.client_width != client->right || g_gl.client_height != client->bottom) {
        if (!SetWindowPos(g_gl.window, NULL, 0, 0, client->right, client->bottom,
                          SWP_NOZORDER | SWP_NOACTIVATE)) return false;
        g_gl.client_width = client->right;
        g_gl.client_height = client->bottom;
    }

    *previous = (CurrentContext){wglGetCurrentDC(), wglGetCurrentContext()};
    if (!wglMakeCurrent(g_gl.dc, g_gl.context)) {
        RestoreContext(*previous);
        return ShaderError("Cannot activate the OpenGL context.", NULL);
    }
    if (g_gl.program || InitShader()) return true;
    RestoreContext(*previous);
    return false;
}

static bool UploadFrame(const void *bits, int width, int height, LONG pitch, bool rgb565) {
    int64_t stride = pitch < 0 ? -(int64_t)pitch : pitch;
    if (!bits || width <= 0 || height <= 0 || stride < (int64_t)width * 2 ||
        (pitch % 2) != 0 || stride / 2 > INT_MAX ||
        (height > 1 && stride > PTRDIFF_MAX / (height - 1))) return false;

    size_t row_size = (size_t)width * 2;
    if (pitch < 0) {
        if (row_size > SIZE_MAX / (size_t)height) return false;
        size_t length = row_size * (size_t)height;
        if (g_gl.rows_capacity < length) {
            uint8_t *rows = realloc(g_gl.rows, length);
            if (!rows) return ShaderError("Cannot allocate the pixel upload buffer.", NULL);
            g_gl.rows = rows;
            g_gl.rows_capacity = length;
        }
        for (int y = 0; y < height; ++y)
            memcpy(g_gl.rows + (size_t)y * row_size, (const uint8_t *)bits + (ptrdiff_t)y * pitch, row_size);
        bits = g_gl.rows;
        stride = (int64_t)row_size;
    }

    GLenum format = rgb565 ? GL_RGB : GL_BGRA;
    GLenum type = rgb565 ? GL_UNSIGNED_SHORT_5_6_5 : GL_UNSIGNED_SHORT_1_5_5_5_REV;
    if (width != g_gl.width || height != g_gl.height) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, format, type, NULL);
        g_gl.width = width;
        g_gl.height = height;
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(stride / 2));
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, format, type, bits);
    return glGetError() == GL_NO_ERROR || ShaderError("Cannot upload the game frame.", NULL);
}

static bool FinishFrame(CurrentContext previous, bool uploaded, const RECT *client, const RECT *destination) {
    bool presented = false;
    if (uploaded) {
        if (!destination) destination = client;
        LONG width = destination->right - destination->left;
        LONG height = destination->bottom - destination->top;
        if (width > 0 && height > 0) {
            /* A custom fragment shader may discard pixels anywhere in the viewport. */
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport(destination->left, client->bottom - destination->bottom, width, height);
            glUniform2f(g_gl.input_size, (GLfloat)g_gl.width, (GLfloat)g_gl.height);
            glUniform2f(g_gl.texture_size, (GLfloat)g_gl.width, (GLfloat)g_gl.height);
            glUniform2f(g_gl.output_size, (GLfloat)width, (GLfloat)height);
            glUniform1i(g_gl.frame_count, (GLint)(++g_gl.frame & INT_MAX));
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            presented = glGetError() == GL_NO_ERROR && SwapBuffers(g_gl.dc) != FALSE;
            if (!presented) ShaderError("Cannot present the GLSL frame.", NULL);
        }
    }
    RestoreContext(previous);
    if (presented && !(GetWindowLongPtrW(g_gl.window, GWL_STYLE) & WS_VISIBLE))
        ShowWindow(g_gl.window, SW_SHOWNA);
    return presented;
}

bool ShaderPresentSurface(HWND window, LPDIRECTDRAWSURFACE4 surface,
                          const RECT *source, const RECT *destination) {
    RECT client;
    CurrentContext previous;
    if (!surface || !BeginFrame(window, &client, &previous)) return false;

    DDSURFACEDESC2 desc = {.dwSize = sizeof(desc)};
    RECT crop;
    if (source) crop = *source;
    RECT *lock_rect = source ? &crop : NULL;
    bool uploaded = false;
    if (SUCCEEDED(IDirectDrawSurface4_Lock(surface, lock_rect, &desc, DDLOCK_READONLY | DDLOCK_DONOTWAIT, NULL))) {
        const DDPIXELFORMAT *pixel = &desc.ddpfPixelFormat;
        bool rgb565 = pixel->dwRBitMask == 0xF800 && pixel->dwGBitMask == 0x07E0;
        bool rgb555 = pixel->dwRBitMask == 0x7C00 && pixel->dwGBitMask == 0x03E0;
        if ((pixel->dwFlags & DDPF_RGB) && pixel->dwRGBBitCount == 16 && pixel->dwBBitMask == 0x001F &&
            (rgb565 || rgb555) && desc.dwWidth <= INT_MAX && desc.dwHeight <= INT_MAX) {
            int width = source ? source->right - source->left : (int)desc.dwWidth;
            int height = source ? source->bottom - source->top : (int)desc.dwHeight;
            uploaded = UploadFrame(desc.lpSurface, width, height, desc.lPitch, rgb565);
        }
        if (FAILED(IDirectDrawSurface4_Unlock(surface, lock_rect))) uploaded = false;
    }
    return FinishFrame(previous, uploaded, &client, destination);
}

bool ShaderPresentDib(HWND window, const void *bits, const BITMAPINFOHEADER *info) {
    if (!bits || !info || info->biSize < sizeof(*info) || info->biPlanes != 1 ||
        info->biBitCount != 16 || info->biCompression != BI_RGB ||
        info->biWidth <= 0 || info->biWidth > (LONG_MAX - 3) / 2 ||
        !info->biHeight || info->biHeight == LONG_MIN) return false;
    LONG pitch = (info->biWidth * 2 + 3) & ~3L;
    LONG height = info->biHeight < 0 ? -info->biHeight : info->biHeight;
    if ((int64_t)pitch * height > PTRDIFF_MAX) return false;
    if (info->biHeight > 0) {
        bits = (const uint8_t *)bits + (ptrdiff_t)(height - 1) * pitch;
        pitch = -pitch;
    }

    RECT client;
    CurrentContext previous;
    if (!BeginFrame(window, &client, &previous)) return false;
    bool uploaded = UploadFrame(bits, info->biWidth, height, pitch, false);
    return FinishFrame(previous, uploaded, &client, NULL);
}

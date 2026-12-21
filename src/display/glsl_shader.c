#include "glsl_shader.h"
#include "../ini_path.h"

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
#define GL_TEXTURE0               0x84C0
#define GL_TEXTURE1               0x84C1
#define GL_ARRAY_BUFFER           0x8892
#define GL_STATIC_DRAW            0x88E4
#define GL_FRAMEBUFFER            0x8D40
#define GL_COLOR_ATTACHMENT0      0x8CE0
#define GL_FRAMEBUFFER_COMPLETE   0x8CD5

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
    X(void, DisableVertexAttribArray, (GLuint)) \
    X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(void, VertexAttrib4f, (GLuint, GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, ActiveTexture, (GLenum)) \
    X(void, GenBuffers, (GLsizei, GLuint *)) \
    X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, BufferData, (GLenum, ptrdiff_t, const void *, GLenum))

#define FRAMEBUFFER_GL_FUNCTIONS(X) \
    X(void, GenFramebuffers, (GLsizei, GLuint *)) \
    X(void, BindFramebuffer, (GLenum, GLuint)) \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
    X(GLenum, CheckFramebufferStatus, (GLenum))

#define DECLARE_GL(type, name, args) static type (APIENTRY *gl##name) args;
SHADER_GL_FUNCTIONS(DECLARE_GL)
FRAMEBUFFER_GL_FUNCTIONS(DECLARE_GL)
#undef DECLARE_GL

static const wchar_t kWindowClass[] = L"DynastyPatches.GlslOutput";
static HINSTANCE g_instance;
static wchar_t g_path[MAX_PATH], g_log_path[MAX_PATH];
static bool g_failed;
static bool g_core_trial;

typedef struct {
    GLuint program;
    GLint vertex, tex_coord, color;
    GLint input_size, texture_size, output_size, frame_count, original_size;
} ShaderPass;

typedef struct {
    GLuint texture, framebuffer;
    int width, height;
} ShaderTarget;

typedef struct {
    ShaderPass first, second;
    GLuint vertices, column_vertices, texture;
    FrameColumns columns;
    ShaderTarget intermediate, output;
    GLint max_viewport[2];
    GLint max_texture;
    int width, height;
    bool second_upscales, core_profile;
} ShaderRenderer;

static struct {
    HWND window, parent;
    HDC dc;
    HGLRC context;
    LONG client_width, client_height;
    ShaderRenderer gl;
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
    if (*g_log_path && !g_core_trial) {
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
        !ReadIniPath(ini, L"Display", L"Shader", g_path)) return false;

    wchar_t *extension = wcsrchr(name + 1, L'.');
    if (extension) {
        *extension = L'\0';
        swprintf_s(g_log_path, ARRAYSIZE(g_log_path), L"%ls.shader.log", ini);
    }
    g_instance = instance;
    return true;
}

static char *ReadShaderSource(const wchar_t *path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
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

static const char *FindVersionNumber(const char *text) {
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
    if (strncmp(text, "version", 7) != 0 || (text[7] != ' ' && text[7] != '\t')) return NULL;
    text += 7;
    while (*text == ' ' || *text == '\t') ++text;
    return text;
}

static GLuint CompileStage(GLenum type, const char *text) {
    const char *number = FindVersionNumber(text);
    const char *version_end = number ? number + strcspn(number, "\r\n") : NULL;
    bool upgrade = g_gl.gl.core_profile && number &&
                   (strncmp(number, "130", 3) == 0 || strncmp(number, "140", 3) == 0) &&
                   (number[3] == '\0' || isspace((unsigned char)number[3]));
    const char *parts[] = {
        upgrade || !number ? (g_gl.gl.core_profile ? "#version 150" : "#version 130") : text,
        type == GL_VERTEX_SHADER ? "\n#define VERTEX 1\n" : "\n#define FRAGMENT 1\n",
        version_end ? version_end : text,
    };
    GLint lengths[] = {
        version_end && !upgrade ? (GLint)(version_end - text) : -1, -1, -1,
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

static GLuint BuildProgram(const wchar_t *path) {
    char *file = ReadShaderSource(path);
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

static GLint Uniform(GLuint program, const char *name, const char *legacy_name) {
    GLint location = glGetUniformLocation(program, name);
    return location >= 0 ? location : glGetUniformLocation(program, legacy_name);
}

static bool InitPass(ShaderPass *pass, const wchar_t *path) {
    GLuint program = BuildProgram(path);
    if (!program) return false;
    pass->program = program;
    pass->vertex = glGetAttribLocation(program, "VertexCoord");
    if (pass->vertex < 0) pass->vertex = glGetAttribLocation(program, "a_position");
    if (pass->vertex < 0) return ShaderError("The shader has no supported vertex position attribute.", NULL);
    pass->tex_coord = glGetAttribLocation(program, "TexCoord");
    if (pass->tex_coord < 0) pass->tex_coord = glGetAttribLocation(program, "a_texCoord");
    pass->color = glGetAttribLocation(program, "COLOR");
    if (pass->color < 0) pass->color = glGetAttribLocation(program, "Color");

    static const GLfloat identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    glUseProgram(program);
    glUniformMatrix4fv(Uniform(program, "MVPMatrix", "rubyMVPMatrix"), 1, GL_FALSE, identity);
    glUniform1i(Uniform(program, "Texture", "rubyTexture"), 0);
    glUniform1i(Uniform(program, "FrameDirection", "rubyFrameDirection"), 1);
    glUniform1i(glGetUniformLocation(program, "PassPrev2Texture"), 1);
    pass->original_size = glGetUniformLocation(program, "PassPrev2TextureSize");
    pass->frame_count = Uniform(program, "FrameCount", "rubyFrameCount");
    pass->input_size = Uniform(program, "InputSize", "rubyInputSize");
    pass->texture_size = Uniform(program, "TextureSize", "rubyTextureSize");
    pass->output_size = Uniform(program, "OutputSize", "rubyOutputSize");
    return true;
}

static bool ContainsIgnoreCaseW(const wchar_t *text, const wchar_t *needle) {
    size_t length = wcslen(needle);
    for (; *text; ++text)
        if (_wcsnicmp(text, needle, length) == 0) return true;
    return false;
}

static void InitTexture(GLuint *texture, GLint filter) {
    glGenTextures(1, texture);
    glBindTexture(GL_TEXTURE_2D, *texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static bool InitTarget(ShaderTarget *target, GLint filter) {
#define LOAD_FBO(type, name, args) \
    { \
        PROC proc = GlProc("gl" #name); \
        if (!proc) proc = GlProc("gl" #name "EXT"); \
        if (!proc) return ShaderError("The OpenGL driver lacks framebuffer support.", "gl" #name); \
        memcpy(&gl##name, &proc, sizeof(proc)); \
    }
    FRAMEBUFFER_GL_FUNCTIONS(LOAD_FBO)
#undef LOAD_FBO
    glGenFramebuffers(1, &target->framebuffer);
    InitTexture(&target->texture, filter);
    return (target->framebuffer && target->texture) || ShaderError("Cannot create a GLSL render target.", NULL);
}

static bool InitShader(void) {
#define LOAD_GL(type, name, args) \
    { \
        PROC proc = GlProc("gl" #name); \
        if (!proc) return ShaderError("The OpenGL driver lacks a required GLSL function.", "gl" #name); \
        memcpy(&gl##name, &proc, sizeof(proc)); \
    }
    SHADER_GL_FUNCTIONS(LOAD_GL)
    if (g_gl.gl.core_profile) {
        void (APIENTRY *gen_arrays)(GLsizei, GLuint *);
        void (APIENTRY *bind_array)(GLuint);
        PROC gen = GlProc("glGenVertexArrays"), bind = GlProc("glBindVertexArray");
        if (!gen || !bind) return ShaderError("Cannot create a Core vertex array.", NULL);
        memcpy(&gen_arrays, &gen, sizeof(gen));
        memcpy(&bind_array, &bind, sizeof(bind));
        GLuint array = 0;
        gen_arrays(1, &array);
        bind_array(array);
    }

    if (!InitPass(&g_gl.gl.first, g_path)) return false;
    const wchar_t *name = g_path;
    for (const wchar_t *p = g_path; *p; ++p)
        if (*p == L'\\' || *p == L'/') name = p + 1;
    static const wchar_t bilinear[] = L"bilinear.glsl";
    size_t length = wcslen(name), suffix = ARRAYSIZE(bilinear) - 1;
    bool is_bilinear = length >= suffix && _wcsicmp(name + length - suffix, bilinear) == 0;
    GLint filter = is_bilinear ? GL_LINEAR : GL_NEAREST;

    wchar_t companion[MAX_PATH + ARRAYSIZE(L".pass1")];
    swprintf_s(companion, ARRAYSIZE(companion), L"%ls.pass1", g_path);
    DWORD attributes = GetFileAttributesW(companion);
    if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        if (!InitPass(&g_gl.gl.second, companion) || !InitTarget(&g_gl.gl.intermediate, filter)) return false;
        g_gl.gl.second_upscales = _wcsicmp(name, L"xbrz-freescale-multipass.glsl") == 0 ||
                                  ContainsIgnoreCaseW(name, L"-pass1scale");
    } else {
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            DWORD error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
                return ShaderError("Cannot check for the companion .pass1 shader.", NULL);
        }
        if (_wcsicmp(name, L"xbrz-freescale-multipass.glsl") == 0)
            return ShaderError("The xBRZ shader requires its companion .pass1 file.", NULL);
    }
#undef LOAD_GL

    static const GLfloat quad[] = {
        /* Screen pass: top row (v=0) at y=+1, bottom row (v=1) at y=-1. */
        -1, 1, -1, -1, 1, 1, 1, -1,
        /* Offscreen pass: keep row 0 at FBO y=0 (v=0) for the second pass. */
        -1, -1, -1, 1, 1, -1, 1, 1,
        /* Shared texture coordinates. */
        0, 0, 0, 1, 1, 0, 1, 1,
    };
    glGenBuffers(1, &g_gl.gl.vertices);
    glBindBuffer(GL_ARRAY_BUFFER, g_gl.gl.vertices);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    InitTexture(&g_gl.gl.texture, filter);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, g_gl.gl.max_viewport);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &g_gl.gl.max_texture);
    glDisable(GL_DITHER);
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

static bool NeedsCoreProfile(void) {
    const char *version = (const char *)glGetString(GL_VERSION);
    if (!version || version[0] < '0' || version[0] > '9' || version[1] != '.') return false;
    int major = version[0] - '0';
    int minor = (version[2] >= '0' && version[2] <= '9') ? version[2] - '0' : 0;
    return major < 3 || (major == 3 && minor < 2);
}

static bool InitContext(void) {
    if (!NeedsCoreProfile()) return InitShader();
    typedef HGLRC (WINAPI *CreateContextAttribsFn)(HDC, HGLRC, const int *);
    PROC proc = GlProc("wglCreateContextAttribsARB");
    if (!proc) return InitShader();
    CreateContextAttribsFn create;
    memcpy(&create, &proc, sizeof(proc));
    const int attributes[] = {
        0x2091, 3, 0x2092, 2, /* WGL_CONTEXT_MAJOR_VERSION_ARB, WGL_CONTEXT_MINOR_VERSION_ARB */
        0x2094, 2, 0x9126, 1, /* WGL_CONTEXT_FLAGS_ARB, WGL_CONTEXT_PROFILE_MASK_ARB */
        0,
    };
    HGLRC core = create(g_gl.dc, NULL, attributes);
    if (!core) return InitShader();
    if (!wglMakeCurrent(g_gl.dc, core)) {
        wglDeleteContext(core);
        if (!wglMakeCurrent(g_gl.dc, g_gl.context))
            return ShaderError("Cannot restore the compatibility OpenGL context.", NULL);
        return InitShader();
    }
    g_gl.gl.core_profile = g_core_trial = true;
    bool initialized = InitShader();
    g_core_trial = false;
    if (initialized) {
        wglDeleteContext(g_gl.context);
        g_gl.context = core;
        return true;
    }
    bool restored = wglMakeCurrent(g_gl.dc, g_gl.context) != FALSE;
    if (!restored) wglMakeCurrent(NULL, NULL);
    wglDeleteContext(core);
    if (!restored) return ShaderError("Cannot restore the compatibility OpenGL context.", NULL);
    g_gl.gl = (ShaderRenderer){0};
    g_failed = false;
    return InitShader();
}

static bool BeginFrame(HWND window, RECT *client, CurrentContext *previous, bool vsync) {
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
    if (g_gl.gl.first.program) return true;
    if (!InitContext()) {
        RestoreContext(*previous);
        return false;
    }
    BOOL (WINAPI *swap_interval)(int);
    PROC swap_proc = GlProc("wglSwapIntervalEXT");
    memcpy(&swap_interval, &swap_proc, sizeof(swap_proc));
    if (swap_interval) swap_interval(vsync ? 1 : 0);
    return true;
}

static bool ReserveRows(size_t size) {
    if (size <= g_gl.rows_capacity) return true;
    uint8_t *rows = realloc(g_gl.rows, size);
    if (!rows) return ShaderError("Cannot allocate the pixel transfer buffer.", NULL);
    g_gl.rows = rows;
    g_gl.rows_capacity = size;
    return true;
}

static bool UploadFrame(const void *bits, int width, int height, LONG pitch, bool rgb565) {
    int64_t stride = pitch < 0 ? -(int64_t)pitch : pitch;
    if (!bits || width <= 0 || height <= 0 || stride < (int64_t)width * 2 ||
        (pitch % 2) != 0 || stride / 2 > INT_MAX ||
        (height > 1 && stride > PTRDIFF_MAX / (height - 1))) return false;
    if (width > g_gl.gl.max_texture || height > g_gl.gl.max_texture)
        return ShaderError("The game frame is larger than the OpenGL texture limit.", NULL);

    size_t row_size = (size_t)width * 2;
    if (pitch < 0) {
        if (row_size > SIZE_MAX / (size_t)height) return false;
        if (!ReserveRows(row_size * (size_t)height)) return false;
        for (int y = 0; y < height; ++y)
            memcpy(g_gl.rows + (size_t)y * row_size, (const uint8_t *)bits + (ptrdiff_t)y * pitch, row_size);
        bits = g_gl.rows;
        stride = (int64_t)row_size;
    }

    GLenum format = rgb565 ? GL_RGB : GL_BGRA;
    GLenum type = rgb565 ? GL_UNSIGNED_SHORT_5_6_5 : GL_UNSIGNED_SHORT_1_5_5_5_REV;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_gl.gl.texture);
    if (width != g_gl.gl.width || height != g_gl.gl.height) {
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, format, type, NULL);
        g_gl.gl.width = width;
        g_gl.gl.height = height;
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(stride / 2));
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, format, type, bits);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    return glGetError() == GL_NO_ERROR || ShaderError("Cannot upload the game frame.", NULL);
}

/* One triangle strip shares the two inner edges. Only the final pass
   changes geometry, so both textures in a two-pass shader stay aligned. */
static void BindColumnVertices(const FrameColumns *columns) {
    ShaderRenderer *renderer = &g_gl.gl;
    if (!renderer->column_vertices) glGenBuffers(1, &renderer->column_vertices);
    glBindBuffer(GL_ARRAY_BUFFER, renderer->column_vertices);
    if (memcmp(&renderer->columns, columns, sizeof(*columns)) == 0) return;
    GLfloat vertices[32];
    for (int i = 0; i < 4; ++i) {
        GLfloat x = 2.0f * columns->output[i] / columns->output[3] - 1.0f;
        GLfloat u = (GLfloat)columns->source[i] / columns->source[3];
        GLfloat *position = vertices + 4 * i, *uv = position + 16;
        position[0] = position[2] = x;
        position[1] = 1.0f;
        position[3] = -1.0f;
        uv[0] = uv[2] = u;
        uv[1] = 0.0f;
        uv[3] = 1.0f;
    }
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    renderer->columns = *columns;
}

static void DrawPass(const ShaderPass *pass, int input_width, int input_height,
                     LONG output_width, LONG output_height, GLint frame, bool offscreen,
                     const FrameColumns *columns) {
    glUseProgram(pass->program);
    glUniform2f(pass->input_size, (GLfloat)input_width, (GLfloat)input_height);
    glUniform2f(pass->texture_size, (GLfloat)input_width, (GLfloat)input_height);
    glUniform2f(pass->output_size, (GLfloat)output_width, (GLfloat)output_height);
    glUniform2f(pass->original_size, (GLfloat)g_gl.gl.width, (GLfloat)g_gl.gl.height);
    glUniform1i(pass->frame_count, frame);
    if (columns) BindColumnVertices(columns);
    glVertexAttribPointer((GLuint)pass->vertex, 2, GL_FLOAT, GL_FALSE, 0,
                          offscreen ? (const void *)(8 * sizeof(GLfloat)) : NULL);
    glEnableVertexAttribArray((GLuint)pass->vertex);
    if (pass->tex_coord >= 0) {
        glVertexAttribPointer((GLuint)pass->tex_coord, 2, GL_FLOAT, GL_FALSE, 0,
                              (const void *)(16 * sizeof(GLfloat)));
        glEnableVertexAttribArray((GLuint)pass->tex_coord);
    }
    if (pass->color >= 0) glVertexAttrib4f((GLuint)pass->color, 1, 1, 1, 1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, columns ? 8 : 4);
    if (columns) glBindBuffer(GL_ARRAY_BUFFER, g_gl.gl.vertices);
    glDisableVertexAttribArray((GLuint)pass->vertex);
    if (pass->tex_coord >= 0) glDisableVertexAttribArray((GLuint)pass->tex_coord);
}

static bool PrepareTarget(ShaderTarget *target, int width, int height) {
    if (width == target->width && height == target->height) return true;
    if (width > g_gl.gl.max_texture || height > g_gl.gl.max_texture)
        return ShaderError("The GLSL target exceeds the OpenGL texture limit.", NULL);
    if (!target->texture && !InitTarget(target, GL_NEAREST)) return false;
    glBindTexture(GL_TEXTURE_2D, target->texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, g_gl.gl.texture);
    glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target->texture, 0);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete || glGetError() != GL_NO_ERROR)
        return ShaderError("Cannot prepare the GLSL frame buffer.", NULL);
    target->width = width;
    target->height = height;
    return true;
}

static bool DrawFrame(const RECT *client, const RECT *destination, const FrameColumns *columns,
                      const void **bgra) {
    LONG width = destination->right - destination->left;
    LONG height = destination->bottom - destination->top;
    if (width <= 0 || height <= 0) return false;
    if (columns && !FrameColumnsFit(columns, g_gl.gl.width, width)) return false;
    if (width > g_gl.gl.max_viewport[0] || height > g_gl.gl.max_viewport[1])
        return ShaderError("The output is larger than the OpenGL viewport limit.", NULL);
    if (bgra) {
        if ((size_t)width > SIZE_MAX / 4 / (size_t)height ||
            !PrepareTarget(&g_gl.gl.output, width, height) ||
            !ReserveRows((size_t)width * height * 4)) return false;
    }

    GLint frame = (GLint)(++g_gl.frame & INT_MAX);
    int input_width = g_gl.gl.width, input_height = g_gl.gl.height;
    const ShaderPass *pass = &g_gl.gl.first;
    if (g_gl.gl.second.program) {
        int intermediate_width = g_gl.gl.second_upscales ? input_width : (int)width;
        int intermediate_height = g_gl.gl.second_upscales ? input_height : (int)height;
        if (!PrepareTarget(&g_gl.gl.intermediate, intermediate_width, intermediate_height)) return false;
        glBindFramebuffer(GL_FRAMEBUFFER, g_gl.gl.intermediate.framebuffer);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_gl.gl.texture);
        glViewport(0, 0, intermediate_width, intermediate_height);
        glClear(GL_COLOR_BUFFER_BIT);
        /* Keep the first row at texture coordinate zero for the second pass. */
        DrawPass(pass, input_width, input_height, width, height, frame, true, NULL);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, g_gl.gl.texture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_gl.gl.intermediate.texture);
        input_width = intermediate_width;
        input_height = intermediate_height;
        pass = &g_gl.gl.second;
    }
    /* A custom fragment shader may discard pixels anywhere in the viewport. */
    if (bgra) glBindFramebuffer(GL_FRAMEBUFFER, g_gl.gl.output.framebuffer);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(bgra ? 0 : destination->left, bgra ? 0 : client->bottom - destination->bottom, width, height);
    DrawPass(pass, input_width, input_height, width, height, frame, false, columns);
    if (g_gl.gl.second.program) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }
    if (bgra) {
        /* The hidden WGL window owns only the context. Never depend on its
           visibility or swap chain when DirectDraw owns the display. */
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, g_gl.rows);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (glGetError() != GL_NO_ERROR) return ShaderError("Cannot read back the GLSL frame.", NULL);
        *bgra = g_gl.rows;
        return true;
    }
    return (glGetError() == GL_NO_ERROR && SwapBuffers(g_gl.dc)) ||
           ShaderError("Cannot present the GLSL frame.", NULL);
}

static bool FinishFrame(CurrentContext previous, bool uploaded, const RECT *client,
                        const RECT *destination, const FrameColumns *columns, const void **bgra) {
    bool presented = uploaded && DrawFrame(client, destination ? destination : client, columns, bgra);
    RestoreContext(previous);
    if (presented && !bgra && !(GetWindowLongPtrW(g_gl.window, GWL_STYLE) & WS_VISIBLE))
        ShowWindow(g_gl.window, SW_SHOWNA);
    return presented;
}

bool ShaderPresentSurface(HWND window, LPDIRECTDRAWSURFACE4 surface,
                          const RECT *source, const RECT *destination, const FrameColumns *columns,
                          bool vsync, const void **bgra) {
    if (bgra) *bgra = NULL;
    if (source && (source->left < 0 || source->top < 0 ||
                   source->left >= source->right || source->top >= source->bottom)) return false;
    RECT client;
    CurrentContext previous;
    if (!surface || !BeginFrame(window, &client, &previous, vsync)) return false;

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
            (rgb565 || rgb555) && desc.dwWidth <= INT_MAX && desc.dwHeight <= INT_MAX &&
            (!source || ((DWORD)source->right <= desc.dwWidth && (DWORD)source->bottom <= desc.dwHeight))) {
            int width = source ? source->right - source->left : (int)desc.dwWidth;
            int height = source ? source->bottom - source->top : (int)desc.dwHeight;
            uploaded = UploadFrame(desc.lpSurface, width, height, desc.lPitch, rgb565);
        }
        if (FAILED(IDirectDrawSurface4_Unlock(surface, lock_rect))) uploaded = false;
    }
    return FinishFrame(previous, uploaded, &client, destination, columns, bgra);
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
    if (!BeginFrame(window, &client, &previous, false)) return false;
    bool uploaded = UploadFrame(bits, info->biWidth, height, pitch, false);
    return FinishFrame(previous, uploaded, &client, NULL, NULL, NULL);
}

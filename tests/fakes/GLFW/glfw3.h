#pragma once

// Stands in for the real header so PdfViewer can be tested without OpenGL.
// Only tracks which textures are alive.

#include <set>

using GLuint = unsigned int;

#define GL_TEXTURE_2D 0
#define GL_TEXTURE_MIN_FILTER 0
#define GL_TEXTURE_MAG_FILTER 0
#define GL_TEXTURE_WRAP_S 0
#define GL_TEXTURE_WRAP_T 0
#define GL_LINEAR 0
#define GL_NEAREST 0
#define GL_RGBA 0
#define GL_UNSIGNED_BYTE 0

inline std::set<GLuint> g_liveTextures;

inline void glGenTextures(int, GLuint *texture)
{
    static GLuint next = 0;
    *texture = ++next;
    g_liveTextures.insert(*texture);
}
inline void glDeleteTextures(int, const GLuint *texture)
{
    g_liveTextures.erase(*texture);
}
inline void glBindTexture(int, GLuint) {}
inline void glTexParameteri(int, int, int) {}
inline void glTexImage2D(int, int, int, int, int, int, int, int, const void *) {}

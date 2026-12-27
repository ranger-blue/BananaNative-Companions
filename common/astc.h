// Static module images are cached by the companion renderer.
#pragma once
#include "nvn_deswizzle.h"
#include <EGL/egl.h>
#include <GLES3/gl32.h>
// Sample the game's ASTC texture once on the companion worker. Its EGL context
// is private. Never terminate the process-wide display or touch the game surface.
static uint8_t *decode_astc(unsigned width,unsigned height, const uint8_t *blocks, size_t size) {
    if (eglGetCurrentContext()!=EGL_NO_CONTEXT) return NULL;
    EGLDisplay display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display==EGL_NO_DISPLAY || !eglInitialize(display,NULL,NULL)) return NULL;
    const EGLint attr[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig cfg;
    EGLint count;
    if (!eglChooseConfig(display,attr,&cfg,1,&count) || !count) return NULL;
    const EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLContext ctx=eglCreateContext(display,cfg,EGL_NO_CONTEXT,version);
    if (ctx==EGL_NO_CONTEXT) return NULL;
    const EGLint dims[]={EGL_WIDTH,width,EGL_HEIGHT,height,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(display,cfg,dims);
    uint8_t *rgba=NULL;
    if (surface!=EGL_NO_SURFACE && eglMakeCurrent(display,surface,surface,ctx)) {
        const char *src[]={
            "#version 300 es\nout vec2 uv;void main(){uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(uv*2.-1.,0.,1.);}",
            "#version 300 es\nprecision highp float;in vec2 uv;uniform sampler2D tex;out vec4 col;void main(){col=texture(tex,uv);}"};
        GLuint program=glCreateProgram();
        for (int i=0;i<2;++i) {
            GLuint s=glCreateShader(i?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);
            glShaderSource(s,1,&src[i],NULL);
            glCompileShader(s);
            glAttachShader(program,s);
            glDeleteShader(s);
        }
        glLinkProgram(program);
        glUseProgram(program);
        GLuint tex;
        glGenTextures(1,&tex);
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_COMPRESSED_RGBA_ASTC_4x4,width,height,0,size,blocks);
        glDrawArrays(GL_TRIANGLES,0,3);
        rgba=malloc(width*height*4);
        if (rgba) glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        if (glGetError()!=GL_NO_ERROR) { free(rgba); rgba=NULL; }
        eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    }
    if (surface!=EGL_NO_SURFACE) eglDestroySurface(display,surface);
    eglDestroyContext(display,ctx);
    return rgba;
}


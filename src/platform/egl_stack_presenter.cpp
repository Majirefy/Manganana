#ifndef __linux__
#include "platform/egl_stack_presenter.hpp"
namespace manganana::platform {
EglStackPresenter::EglStackPresenter() = default;
EglStackPresenter::~EglStackPresenter() = default;
bool EglStackPresenter::init() { return false; }
bool EglStackPresenter::present(const void*, int, int) { return false; }
bool EglStackPresenter::makeCurrent() { return false; }
bool EglStackPresenter::presentTexture(unsigned int, int, int) { return false; }
int EglStackPresenter::panelWidth() const { return 0; }
int EglStackPresenter::panelHeight() const { return 0; }
}
#else
#include "platform/egl_stack_presenter.hpp"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <xf86drmMode.h>
#include <gbm.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
namespace manganana::platform {
namespace {
int xio(int fd, unsigned long req, void* arg) { int r; do r=ioctl(fd,req,arg); while(r<0&&(errno==EINTR||errno==EAGAIN)); return r; }
struct Panel { uint32_t conn=0,crtc=0,w=0,h=0; gbm_surface* surf=nullptr; EGLSurface es=EGL_NO_SURFACE; uint32_t fb=0; gbm_bo* prev=nullptr; bool first=true; };
GLuint shader(GLenum t,const char* src){ GLuint s=glCreateShader(t); glShaderSource(s,1,&src,nullptr); glCompileShader(s); GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok); if(!ok){char b[512];glGetShaderInfoLog(s,512,nullptr,b);std::fprintf(stderr,"shader: %s\n",b);glDeleteShader(s);return 0;} return s; }
}
struct EglStackPresenter::Impl {
 int fd=-1; gbm_device* gbm=nullptr; EGLDisplay dpy=EGL_NO_DISPLAY; EGLContext ctx=EGL_NO_CONTEXT; EGLConfig cfg=nullptr; Panel p[2]; GLuint tex=0,prog=0,pos=0,uv=0,us=0;
 GLuint progRgba=0,pos2=0,uv2=0,us2=0;
 bool find(){ drm_mode_card_res res{}; uint32_t cs[32]{}; if(xio(fd,DRM_IOCTL_MODE_GETRESOURCES,&res)<0)return false; if(res.count_connectors>32)res.count_connectors=32; res.connector_id_ptr=(uint64_t)(uintptr_t)cs; res.count_fbs=res.count_crtcs=res.count_encoders=0; if(xio(fd,DRM_IOCTL_MODE_GETRESOURCES,&res)<0)return false; int n=0; for(uint32_t i=0;i<res.count_connectors;i++){drm_mode_get_connector c{};c.connector_id=cs[i];if(xio(fd,DRM_IOCTL_MODE_GETCONNECTOR,&c)<0)continue;if(c.connection!=1||!c.encoder_id||c.connector_type!=DRM_MODE_CONNECTOR_DSI)continue;drm_mode_get_encoder e{};e.encoder_id=c.encoder_id;if(xio(fd,DRM_IOCTL_MODE_GETENCODER,&e)<0||!e.crtc_id)continue;drm_mode_crtc cr{};cr.crtc_id=e.crtc_id;if(xio(fd,DRM_IOCTL_MODE_GETCRTC,&cr)<0||!cr.mode_valid)continue;int k=c.connector_type_id==2?0:(c.connector_type_id==1?1:-1);if(k<0||p[k].conn)continue;p[k].conn=cs[i];p[k].crtc=e.crtc_id;p[k].w=cr.mode.hdisplay;p[k].h=cr.mode.vdisplay;n++;} return n==2; }
 bool make(Panel& q){ q.surf=gbm_surface_create(gbm,q.w,q.h,GBM_FORMAT_XRGB8888,GBM_BO_USE_SCANOUT|GBM_BO_USE_RENDERING); if(!q.surf)return false; EGLint ca[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE}; EGLint n=0; if(!eglChooseConfig(dpy,ca,&cfg,1,&n)||n<1)return false; q.es=eglCreateWindowSurface(dpy,cfg,q.surf,nullptr); return q.es!=EGL_NO_SURFACE; }
 bool flip(Panel& q,uint32_t fb){ if(q.first){drm_mode_crtc sc{};sc.crtc_id=q.crtc;sc.fb_id=fb;sc.set_connectors_ptr=(uint64_t)(uintptr_t)&q.conn;sc.count_connectors=1;drm_mode_crtc cur{};cur.crtc_id=q.crtc;if(xio(fd,DRM_IOCTL_MODE_GETCRTC,&cur)<0||!cur.mode_valid)return false;sc.mode=cur.mode;sc.mode_valid=1;if(xio(fd,DRM_IOCTL_MODE_SETCRTC,&sc)<0){std::perror("setcrtc");return false;}q.first=false;return true;}drm_mode_crtc_page_flip pf{};pf.crtc_id=q.crtc;pf.fb_id=fb;pf.flags=DRM_MODE_PAGE_FLIP_EVENT;if(xio(fd,DRM_IOCTL_MODE_PAGE_FLIP,&pf)<0){std::perror("pageflip");return false;}struct pollfd pfd{fd,POLLIN,0}; if(poll(&pfd,1,100)>0){char b[256];read(fd,b,sizeof b);}return true;}
};
EglStackPresenter::EglStackPresenter():impl_(new Impl) {}
int EglStackPresenter::panelWidth() const { return impl_ ? (int)impl_->p[0].w : 0; }
int EglStackPresenter::panelHeight() const { return impl_ ? (int)impl_->p[0].h : 0; }
bool EglStackPresenter::makeCurrent(){ if(!impl_||impl_->dpy==EGL_NO_DISPLAY)return false; return eglMakeCurrent(impl_->dpy,impl_->p[0].es,impl_->p[0].es,impl_->ctx); }
bool EglStackPresenter::presentTexture(unsigned int tex,int w,int h){
 if(!impl_||!tex||w!=1536||h!=1024)return false; Impl& s=*impl_; if(!s.progRgba){const char* vs="attribute vec2 a; attribute vec2 t; varying vec2 v; void main(){v=t;gl_Position=vec4(a,0,1);}";const char* fs="precision mediump float; varying vec2 v; uniform sampler2D s; void main(){gl_FragColor=vec4(texture2D(s,v).rgb,1.0);}";GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return false;s.progRgba=glCreateProgram();glAttachShader(s.progRgba,v);glAttachShader(s.progRgba,f);glLinkProgram(s.progRgba);glDeleteShader(v);glDeleteShader(f);GLint ok;glGetProgramiv(s.progRgba,GL_LINK_STATUS,&ok);if(!ok)return false;s.pos2=glGetAttribLocation(s.progRgba,"a");s.uv2=glGetAttribLocation(s.progRgba,"t");s.us2=glGetUniformLocation(s.progRgba,"s");}
 glBindFramebuffer(GL_FRAMEBUFFER,0);glUseProgram(s.progRgba);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex);glUniform1i(s.us2,0);glEnableVertexAttribArray(s.pos2);glEnableVertexAttribArray(s.uv2);
 for(int i=0;i<2;i++){Panel& q=s.p[i];if(!eglMakeCurrent(s.dpy,q.es,q.es,s.ctx))return false;glViewport(0,0,q.w,q.h);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);float u0=i==0?0.0f:0.5f;float u1=i==0?0.5f:1.0f;GLfloat a[]={-1,-1,u1,0.0f, 1,-1,u1,1.0f, 1,1,u0,1.0f, -1,-1,u1,0.0f, 1,1,u0,1.0f, -1,1,u0,0.0f};glVertexAttribPointer(s.pos2,2,GL_FLOAT,GL_FALSE,4*sizeof(float),a);glVertexAttribPointer(s.uv2,2,GL_FLOAT,GL_FALSE,4*sizeof(float),a+2);glDrawArrays(GL_TRIANGLES,0,6);if(!eglSwapBuffers(s.dpy,q.es))return false;gbm_bo* bo=gbm_surface_lock_front_buffer(q.surf);if(!bo)return false;uint32_t stride=gbm_bo_get_stride(bo),handle=gbm_bo_get_handle(bo).u32,fb=0;if(drmModeAddFB(s.fd,q.w,q.h,24,32,stride,handle,&fb)!=0){gbm_surface_release_buffer(q.surf,bo);return false;}if(!s.flip(q,fb)){uint32_t id=fb;xio(s.fd,DRM_IOCTL_MODE_RMFB,&id);gbm_surface_release_buffer(q.surf,bo);return false;}if(q.prev)gbm_surface_release_buffer(q.surf,q.prev);q.prev=bo;q.fb=fb;}return true;
}
EglStackPresenter::~EglStackPresenter(){ if(!impl_)return; for(auto& q:impl_->p){if(q.prev&&q.surf)gbm_surface_release_buffer(q.surf,q.prev);if(q.fb){uint32_t id=q.fb;xio(impl_->fd,DRM_IOCTL_MODE_RMFB,&id);}if(q.es!=EGL_NO_SURFACE)eglDestroySurface(impl_->dpy,q.es);if(q.surf)gbm_surface_destroy(q.surf);} if(impl_->dpy!=EGL_NO_DISPLAY)eglTerminate(impl_->dpy); if(impl_->gbm)gbm_device_destroy(impl_->gbm); if(impl_->fd>=0)::close(impl_->fd); delete impl_; }
bool EglStackPresenter::init(){
 Impl& s=*impl_; s.fd=open("/dev/dri/card0",O_RDWR|O_CLOEXEC); if(s.fd<0){std::perror("drm");return false;} if(xio(s.fd,DRM_IOCTL_SET_MASTER,nullptr)<0){std::perror("master");return false;} if(!s.find()){std::fprintf(stderr,"panels not found\n");return false;} s.gbm=gbm_create_device(s.fd); if(!s.gbm)return false; s.dpy=eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR,s.gbm,nullptr); if(s.dpy==EGL_NO_DISPLAY)return false; EGLint maj,min; if(!eglInitialize(s.dpy,&maj,&min))return false; EGLint ca[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE}; EGLint n=0; if(!eglChooseConfig(s.dpy,ca,&s.cfg,1,&n)||n<1)return false; EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE}; s.ctx=eglCreateContext(s.dpy,s.cfg,EGL_NO_CONTEXT,xa); if(s.ctx==EGL_NO_CONTEXT)return false; if(!s.make(s.p[0])||!s.make(s.p[1]))return false; if(!eglMakeCurrent(s.dpy,s.p[0].es,s.p[0].es,s.ctx))return false; const char* vs="attribute vec2 a; attribute vec2 t; varying vec2 v; void main(){v=t; gl_Position=vec4(a,0,1);}"; const char* fs="precision mediump float; varying vec2 v; uniform sampler2D s; void main(){gl_FragColor=vec4(texture2D(s,v).bgra.rgb,1.0);}"; GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs); if(!v||!f)return false; s.prog=glCreateProgram();glAttachShader(s.prog,v);glAttachShader(s.prog,f);glLinkProgram(s.prog);glDeleteShader(v);glDeleteShader(f); GLint ok;glGetProgramiv(s.prog,GL_LINK_STATUS,&ok);if(!ok)return false; s.pos=glGetAttribLocation(s.prog,"a");s.uv=glGetAttribLocation(s.prog,"t");s.us=glGetUniformLocation(s.prog,"s"); glGenTextures(1,&s.tex);glBindTexture(GL_TEXTURE_2D,s.tex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE); std::fprintf(stderr,"EGL stack ready %ux%u / %ux%u\n",s.p[0].w,s.p[0].h,s.p[1].w,s.p[1].h); return true;
}
bool EglStackPresenter::present(const void* rgba,int w,int h){ if(!impl_||w!=1024||h!=1536||!rgba)return false; Impl& s=*impl_; glBindTexture(GL_TEXTURE_2D,s.tex);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1024,1536,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba); glBindFramebuffer(GL_FRAMEBUFFER,0);glUseProgram(s.prog);glUniform1i(s.us,0);glEnableVertexAttribArray(s.pos);glEnableVertexAttribArray(s.uv); for(int i=0;i<2;i++){Panel& q=s.p[i];if(!eglMakeCurrent(s.dpy,q.es,q.es,s.ctx))return false;glViewport(0,0,q.w,q.h);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);float v0=i==0?0.5f:1.0f;float v1=i==0?0.0f:0.5f;GLfloat a[]={-1,-1,0,v0, 1,-1,1,v0, 1,1,1,v1, -1,-1,0,v0, 1,1,1,v1, -1,1,0,v1};glVertexAttribPointer(s.pos,2,GL_FLOAT,GL_FALSE,4*sizeof(float),a);glVertexAttribPointer(s.uv,2,GL_FLOAT,GL_FALSE,4*sizeof(float),a+2);glDrawArrays(GL_TRIANGLES,0,6);if(!eglSwapBuffers(s.dpy,q.es))return false;gbm_bo* bo=gbm_surface_lock_front_buffer(q.surf);if(!bo)return false;uint32_t stride=gbm_bo_get_stride(bo),handle=gbm_bo_get_handle(bo).u32,fb=0;if(drmModeAddFB(s.fd,q.w,q.h,24,32,stride,handle,&fb)!=0){gbm_surface_release_buffer(q.surf,bo);return false;}if(!s.flip(q,fb)){uint32_t id=fb;xio(s.fd,DRM_IOCTL_MODE_RMFB,&id);gbm_surface_release_buffer(q.surf,bo);return false;}if(q.prev)gbm_surface_release_buffer(q.surf,q.prev);q.prev=bo;q.fb=fb;} return true; }
}
#endif

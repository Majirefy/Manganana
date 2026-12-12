#ifndef __linux__
#include "platform/drm_stack_presenter.hpp"
namespace manganana::platform {
DrmStackPresenter::DrmStackPresenter() = default;
DrmStackPresenter::~DrmStackPresenter() = default;
bool DrmStackPresenter::init() { return false; }
bool DrmStackPresenter::present(const void*, int, int, int) { return false; }
bool DrmStackPresenter::findPanels() { return false; }
bool DrmStackPresenter::makeBuffers(Panel&) { return false; }
bool DrmStackPresenter::flip(Panel&, uint32_t, bool) { return false; }
bool DrmStackPresenter::waitFlip() { return false; }
void DrmStackPresenter::freePanel(Panel&) {}
}
#else
#include "platform/drm_stack_presenter.hpp"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <xf86drmMode.h>

namespace manganana::platform {
namespace {
int xioctl(int fd, unsigned long req, void* arg) {
  int r;
  do r = ioctl(fd, req, arg); while (r < 0 && (errno == EINTR || errno == EAGAIN));
  return r;
}
}
DrmStackPresenter::DrmStackPresenter() = default;
DrmStackPresenter::~DrmStackPresenter() {
  freePanel(top_); freePanel(bottom_);
  if (fd_ >= 0) {
    xioctl(fd_, DRM_IOCTL_DROP_MASTER, nullptr);
    ::close(fd_);
  }
}
bool DrmStackPresenter::findPanels() {
  struct drm_mode_card_res res {};
  uint32_t conns[32] {};
  if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return false;
  if (res.count_connectors > 32) res.count_connectors = 32;
  res.connector_id_ptr = reinterpret_cast<uint64_t>(conns);
  res.count_fbs = res.count_crtcs = res.count_encoders = 0;
  if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return false;
  int found = 0;
  for (uint32_t i = 0; i < res.count_connectors; ++i) {
    struct drm_mode_get_connector c {};
    c.connector_id = conns[i];
    if (xioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &c) < 0) continue;
    if (c.connection != 1 || !c.encoder_id ||
        c.connector_type != DRM_MODE_CONNECTOR_DSI) continue;
    struct drm_mode_get_encoder e {};
    e.encoder_id = c.encoder_id;
    if (xioctl(fd_, DRM_IOCTL_MODE_GETENCODER, &e) < 0 || !e.crtc_id) continue;
    struct drm_mode_crtc cr {};
    cr.crtc_id = e.crtc_id;
    if (xioctl(fd_, DRM_IOCTL_MODE_GETCRTC, &cr) < 0 || !cr.mode_valid) continue;
    Panel* dst = c.connector_type_id == 2 ? &top_ : (c.connector_type_id == 1 ? &bottom_ : nullptr);
    if (!dst || dst->conn) continue;
    dst->conn = conns[i]; dst->crtc = e.crtc_id;
    dst->w = cr.mode.hdisplay; dst->h = cr.mode.vdisplay;
    if (dst->w != 1024 || dst->h != 768) {
      std::fprintf(stderr, "drm: DSI-%u mode %ux%u != 1024x768\n",
                   c.connector_type_id, dst->w, dst->h);
    }
    ++found;
  }
  return found == 2;
}
bool DrmStackPresenter::makeBuffers(Panel& p) {
  for (int k = 0; k < 2; ++k) {
    struct drm_mode_create_dumb cd {};
    cd.width = p.w; cd.height = p.h; cd.bpp = 32;
    if (xioctl(fd_, DRM_IOCTL_MODE_CREATE_DUMB, &cd) < 0) return false;
    p.buf[k].handle = cd.handle; p.buf[k].pitch = cd.pitch; p.buf[k].size = cd.size;
    struct drm_mode_fb_cmd fb {};
    fb.width = p.w; fb.height = p.h; fb.pitch = cd.pitch; fb.bpp = 32;
    fb.depth = 24; fb.handle = cd.handle;
    if (xioctl(fd_, DRM_IOCTL_MODE_ADDFB, &fb) < 0) return false;
    p.buf[k].fb = fb.fb_id;
    struct drm_mode_map_dumb md {};
    md.handle = cd.handle;
    if (xioctl(fd_, DRM_IOCTL_MODE_MAP_DUMB, &md) < 0) return false;
    p.buf[k].map = static_cast<uint8_t*>(
        mmap(nullptr, cd.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, md.offset));
    if (p.buf[k].map == MAP_FAILED) { p.buf[k].map = nullptr; return false; }
    std::memset(p.buf[k].map, 0, cd.size);
  }
  return true;
}
bool DrmStackPresenter::flip(Panel& p, uint32_t fb, bool wait) {
  if (p.first) {
    struct drm_mode_crtc sc {};
    sc.crtc_id = p.crtc; sc.fb_id = fb;
    sc.set_connectors_ptr = reinterpret_cast<uint64_t>(&p.conn);
    sc.count_connectors = 1;
    struct drm_mode_crtc cur {};
    cur.crtc_id = p.crtc;
    if (xioctl(fd_, DRM_IOCTL_MODE_GETCRTC, &cur) < 0 || !cur.mode_valid) return false;
    sc.mode = cur.mode; sc.mode_valid = 1;
    if (xioctl(fd_, DRM_IOCTL_MODE_SETCRTC, &sc) < 0) {
      std::perror("drm setcrtc");
      return false;
    }
    p.first = false; return true;
  }
  struct drm_mode_crtc_page_flip pf {};
  pf.crtc_id = p.crtc; pf.fb_id = fb; pf.flags = DRM_MODE_PAGE_FLIP_EVENT;
  if (xioctl(fd_, DRM_IOCTL_MODE_PAGE_FLIP, &pf) < 0) {
    std::perror("drm page flip");
    return false;
  }
  return wait ? waitFlip() : true;
}
bool DrmStackPresenter::waitFlip() {
  struct pollfd pf {fd_, POLLIN, 0};
  if (poll(&pf, 1, 100) <= 0) return false;
  char ev[512];
  return read(fd_, ev, sizeof ev) > 0;
}
bool DrmStackPresenter::init() {
  fd_ = ::open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
  if (fd_ < 0) { std::perror("drm open"); return false; }
  if (xioctl(fd_, DRM_IOCTL_SET_MASTER, nullptr) < 0) {
    std::perror("drm set master");
    std::fprintf(stderr, "DRM master unavailable (menu still owns DRM)\n");
    return false;
  }
  if (!findPanels()) { std::fprintf(stderr, "drm: two DSI panels not found\n"); return false; }
  if (!makeBuffers(top_) || !makeBuffers(bottom_)) {
    std::fprintf(stderr, "drm: dumb buffers failed\n"); return false;
  }
  return true;
}
bool DrmStackPresenter::present(const void* pixels, int pitch, int w, int h) {
  if (fd_ < 0 || !pixels || w != 1024 || h != 1536) return false;
  auto blit = [&](Panel& p, int y0) {
    int back = p.front ^ 1;
    int rows = static_cast<int>(p.h);
    if (y0 + rows > h) rows = h - y0;
    for (int y = 0; y < rows; ++y) {
      const uint8_t* src = static_cast<const uint8_t*>(pixels) +
                           static_cast<size_t>(y0 + y) * pitch;
      std::memcpy(p.buf[back].map + static_cast<size_t>(y) * p.buf[back].pitch,
                  src, static_cast<size_t>(p.w) * 4);
    }
  };
  int back = top_.front ^ 1;
  blit(top_, 0);
  if (!flip(top_, top_.buf[back].fb, false)) return false;
  top_.front = back;
  back = bottom_.front ^ 1;
  blit(bottom_, static_cast<int>(top_.h));
  if (!flip(bottom_, bottom_.buf[back].fb, false)) return false;
  bottom_.front = back;
  waitFlip();
  return true;
}
void DrmStackPresenter::freePanel(Panel& p) {
  for (auto& b : p.buf) {
    if (b.map) munmap(b.map, b.size);
    if (b.fb) { uint32_t id = b.fb; xioctl(fd_, DRM_IOCTL_MODE_RMFB, &id); }
    if (b.handle) { struct drm_mode_destroy_dumb dd {}; dd.handle = b.handle; xioctl(fd_, DRM_IOCTL_MODE_DESTROY_DUMB, &dd); }
  }
  p = Panel{};
}
}
#endif

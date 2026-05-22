#ifndef NVIDEO_PLANE_CONTROL_H
#define NVIDEO_PLANE_CONTROL_H

int nvideo_plane_activate(unsigned long width, unsigned long height);
int nvideo_plane_activate_rect(unsigned long width,
                               unsigned long height,
                               unsigned long x,
                               unsigned long y,
                               unsigned long rect_width,
                               unsigned long rect_height);
void nvideo_plane_deactivate(void);

#endif

# SPDX-License-Identifier: GPL-2.0

vs_drm-objs := vs_dc_hw.o \
		vs_dc.o \
		vs_crtc.o \
		vs_drv.o \
		vs_fb.o \
		vs_gem.o \
		vs_plane.o \
		vs_simple_enc.o

vs_drm-$(CONFIG_VERISILICON_VIRTUAL_DISPLAY) += vs_virtual.o
obj-$(CONFIG_DRM_VERISILICON) += vs_drm.o

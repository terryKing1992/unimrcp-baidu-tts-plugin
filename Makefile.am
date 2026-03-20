MAINTAINERCLEANFILES   = Makefile.in

AM_CFLAGS = $(MRCP_DEFINES) $(MPF_DEFINES) $(APR_TOOLKIT_DEFINES) $(APR_DEFINES) $(APU_DEFINES)

AM_CPPFLAGS = -I$(top_srcdir)/plugins/baidu-synth/include \
              $(MRCP_ENGINE_INCLUDES) $(MRCP_INCLUDES) $(MPF_INCLUDES) \
              $(APR_TOOLKIT_INCLUDES) $(APR_INCLUDES) $(APU_INCLUDES)

pkgplugin_LTLIBRARIES = baidusynth.la

baidusynth_la_SOURCES = \
	src/baidu_synth_engine.c \
	src/baidu_synth_channel.c \
	src/baidu_audio_buffer.c \
	src/baidu_tts_client.c

baidusynth_la_LDFLAGS = -module -avoid-version -shared
baidusynth_la_LIBADD = \
	$(top_builddir)/libs/mrcp-engine/libmrcpengine.la \
	$(top_builddir)/libs/mrcp/libmrcp.la \
	$(top_builddir)/libs/mpf/libmpf.la \
	$(top_builddir)/libs/apr-toolkit/libaprtoolkit.la \
	$(APU_LIBS) $(APR_LIBS) -lwebsockets -ljansson -lssl -lcrypto -lpthread
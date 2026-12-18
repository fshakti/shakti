# GNU Make build: standalone CLI.
BUILD := .build
SHAKTI := $(BUILD)/shakti
.DEFAULT_GOAL := build
UNAME_S := $(shell uname -s 2>/dev/null || echo unknown)
UNAME_M := $(shell uname -m 2>/dev/null || echo unknown)
ifeq ($(UNAME_S),Linux)
  DIST_OS := linux
else ifeq ($(UNAME_S),Darwin)
  DIST_OS := darwin
endif
DIST_ARCH := $(UNAME_M)
DIST_DIR := build/$(DIST_OS)-$(DIST_ARCH)
DIST_BIN := $(DIST_DIR)/shakti

ifeq ($(UNAME_S),Darwin)
  CC ?= clang
  OBJC ?= clang
  SHAKTI_USE_ACCELERATE ?= 1
endif
CC ?= gcc

ifeq ($(UNAME_S),Darwin)
  ifneq ($(wildcard /opt/homebrew/opt/libomp/include/omp.h),)
    LIBOMP_PREFIX := /opt/homebrew/opt/libomp
  else ifneq ($(wildcard /usr/local/opt/libomp/include/omp.h),)
    LIBOMP_PREFIX := /usr/local/opt/libomp
  endif
  ifneq ($(LIBOMP_PREFIX),)
    OMP_CFLAGS = -Xpreprocessor -fopenmp -I$(LIBOMP_PREFIX)/include
    OMP_LDFLAGS = -L$(LIBOMP_PREFIX)/lib -lomp
  else
    $(warning libomp not found — OpenMP disabled. Install with: brew install libomp)
  endif
else
  OMP_CFLAGS = -fopenmp
  # Let the compiler select the same OpenMP runtime for parallel regions and omp_* calls.
  OMP_LDFLAGS = -fopenmp
endif

CFLAGS := -O2 -g -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Wno-unused-result -Wno-format-truncation -Wno-missing-field-initializers -std=gnu11 -D_GNU_SOURCE \
	-I$(BUILD) -Isrc \
	$(OMP_CFLAGS)

# Optional JNI headers for src/shakti_jni.c (Homebrew OpenJDK or JAVA_HOME).
JNI_CFLAGS :=
ifeq ($(JAVA_HOME),)
  ifneq ($(wildcard /opt/homebrew/opt/openjdk@17/include/jni.h),)
    JAVA_HOME := /opt/homebrew/opt/openjdk@17
  else ifneq ($(wildcard /opt/homebrew/opt/openjdk/include/jni.h),)
    JAVA_HOME := /opt/homebrew/opt/openjdk
  else ifneq ($(wildcard /usr/local/opt/openjdk/include/jni.h),)
    JAVA_HOME := /usr/local/opt/openjdk
  endif
endif
ifneq ($(JAVA_HOME),)
  ifneq ($(wildcard $(JAVA_HOME)/include/jni.h),)
    JNI_CFLAGS += -I$(JAVA_HOME)/include
    ifneq ($(wildcard $(JAVA_HOME)/include/darwin),)
      JNI_CFLAGS += -I$(JAVA_HOME)/include/darwin
    endif
    ifneq ($(wildcard $(JAVA_HOME)/include/linux),)
      JNI_CFLAGS += -I$(JAVA_HOME)/include/linux
    endif
  endif
endif

# -Wno-alloc-size-larger-than is a GCC-only flag; clang rejects it as "unknown
# warning option", so only pass it when the compiler is not clang.
ifeq ($(findstring clang,$(shell $(CC) --version 2>/dev/null)),)
  CFLAGS += -Wno-alloc-size-larger-than
endif

LDFLAGS := -lm $(OMP_LDFLAGS)
ifneq ($(filter Linux,$(UNAME_S)),)
  LDFLAGS += -lrt -ldl
endif
ifeq ($(UNAME_S),Darwin)
  ifeq ($(SHAKTI_USE_ACCELERATE),1)
    CFLAGS += -DSHAKTI_USE_ACCELERATE=1
    LDFLAGS += -framework Accelerate
  endif
  # Raw-PCM audio output (src/pcm.c) uses the AudioQueue C API.
  LDFLAGS += -framework AudioToolbox -framework CoreFoundation
endif

# Raw-PCM audio output on Linux uses ALSA when the dev headers are present.
# Define the macro and link the lib together so src/pcm.c never compiles the
# ALSA backend without -lasound also being linked.
ifeq ($(UNAME_S),Linux)
  ifneq ($(wildcard /usr/include/alsa/asoundlib.h),)
    CFLAGS += -DSHAKTI_PCM_ALSA=1
    LDFLAGS += -lasound
  endif
endif

ifeq ($(filter Linux Darwin,$(UNAME_S)),)
else
  CFLAGS += -DSHAKTI_HAVE_LIBEXPAT=1
  LDFLAGS += -lexpat
endif

# Language sources are separate TUs (lex/parse/eval/...). LTO recovers inlining
# that the old single-file shakti_lang.c got for free — tiny eval() parse of
# jupyter cells is parse-bound without it.
ifeq ($(UNAME_S),Darwin)
  CFLAGS += -flto
  LDFLAGS += -flto
else
  CFLAGS += -flto=auto
  LDFLAGS += -flto=auto
endif

LANG_STANDALONE := src/alloc.c src/value.c src/env.c src/lex.c src/ast.c src/parse.c src/vec_ops.c src/eval.c src/eval_each.c src/import.c src/repl.c src/shakti_lang.c src/builtin.c src/table_sql.c src/mat_simd.c src/vec_kernels.c src/fb_present.c
LIBSRCS_STANDALONE := src/methods.c src/str_ops.c src/stdlib.c src/json_parse.c src/table_io.c src/table_xml.c src/cli_main.c src/input.c src/rest.c src/graph.c src/machine.c src/pcm.c src/subprocess.c

SHAKTI_IPC ?= 1
SHAKTI_RDMA ?= 1
SHAKTI_TLS ?= 1
SHAKTI_WS ?= 1
SHAKTI_SERVER ?= 1

ifeq ($(SHAKTI_WS),1)
  SHAKTI_TLS := 1
endif

ifeq ($(SHAKTI_TLS),1)
  CFLAGS += -DSHAKTI_HAVE_TLS=1
  LIBSRCS_STANDALONE += src/tls.c
  ifeq ($(UNAME_S),Darwin)
    ifneq ($(wildcard /opt/homebrew/opt/openssl@3/include/openssl/ssl.h),)
      CFLAGS += -I/opt/homebrew/opt/openssl@3/include
      TLS_LDFLAGS := -L/opt/homebrew/opt/openssl@3/lib -lssl -lcrypto
    else ifneq ($(wildcard /usr/local/opt/openssl@3/include/openssl/ssl.h),)
      CFLAGS += -I/usr/local/opt/openssl@3/include
      TLS_LDFLAGS := -L/usr/local/opt/openssl@3/lib -lssl -lcrypto
    else
      TLS_LDFLAGS := -lssl -lcrypto
    endif
  else
    TLS_LDFLAGS := -lssl -lcrypto
  endif
endif

ifeq ($(SHAKTI_WS),1)
  CFLAGS += -DSHAKTI_HAVE_WS=1
  LIBSRCS_STANDALONE += src/ws.c
endif

ifeq ($(SHAKTI_SERVER),1)
  CFLAGS += -DSHAKTI_HAVE_SERVER=1
  LIBSRCS_STANDALONE += src/server.c
endif

ifeq ($(SHAKTI_IPC),1)
  CFLAGS += -DSHAKTI_HAVE_IPC=1
  LIBSRCS_STANDALONE += src/ipc.c src/ipc_shm.c src/ipc_mcast.c
  ifeq ($(UNAME_S),Linux)
    ifeq ($(SHAKTI_RDMA),1)
      ifneq ($(wildcard /usr/include/infiniband/verbs.h),)
        ifneq ($(wildcard /usr/include/rdma/rdma_cma.h),)
          CFLAGS += -DSHAKTI_HAVE_RDMA=1
          LIBSRCS_STANDALONE += src/ipc_rdma.c
          IPC_LDFLAGS := -lrdmacm -libverbs
        endif
      endif
    endif
  endif
endif

ifeq ($(UNAME_S),Darwin)
  SHAKTI_TALK ?= 1
else ifeq ($(UNAME_S),Linux)
  ifneq ($(wildcard /usr/include/alsa/asoundlib.h),)
    SHAKTI_TALK ?= 1
  else
    SHAKTI_TALK ?= 0
  endif
else
  SHAKTI_TALK ?= 0
endif

ifeq ($(SHAKTI_TALK),1)
  CFLAGS += -DSHAKTI_HAVE_TALK=1
  ifeq ($(UNAME_S),Darwin)
    TALK_LDFLAGS := -framework AVFoundation -framework AudioToolbox -framework Foundation -framework Speech
    OBJC ?= clang
    TALK_OBJC_FLAGS := -x objective-c -O2 -g -Wall -std=gnu11 -fobjc-arc -DSHAKTI_HAVE_TALK=1 \
	-I$(BUILD) -Isrc
    ifeq ($(SHAKTI_USE_ACCELERATE),1)
      TALK_OBJC_FLAGS += -DSHAKTI_USE_ACCELERATE=1
    endif
  endif
endif

# Always link synth.c (full UI on Linux+X11+ALSA; stubs elsewhere).
SHAKTI_SYNTH ?= 1
SHAKTI_GFX ?= 1
SHAKTI_SONICPI ?= 1
SHAKTI_DSP ?= 1
SHAKTI_STEM ?= 1
SHAKTI_PDF ?= 1
SHAKTI_MIDI ?= 1
SHAKTI_IEFS ?= 1

ifeq ($(SHAKTI_SYNTH),1)
  CFLAGS += -DSHAKTI_HAVE_SYNTH=1
endif

ifeq ($(SHAKTI_GFX),1)
  CFLAGS += -DSHAKTI_HAVE_GFX=1
endif

ifeq ($(SHAKTI_SONICPI),1)
  CFLAGS += -DSHAKTI_HAVE_SONICPI=1
endif

ifeq ($(SHAKTI_DSP),1)
  CFLAGS += -DSHAKTI_HAVE_DSP=1
endif

ifeq ($(SHAKTI_STEM),1)
  CFLAGS += -DSHAKTI_HAVE_STEM=1
endif

ifeq ($(SHAKTI_PDF),1)
  CFLAGS += -DSHAKTI_HAVE_PDF=1
endif

ifeq ($(SHAKTI_MIDI),1)
  CFLAGS += -DSHAKTI_HAVE_MIDI=1
endif

ifeq ($(SHAKTI_IEFS),1)
  CFLAGS += -DSHAKTI_HAVE_IEFS=1
  SHAKTI_HDB ?= 1
  SHAKTI_HLD ?= 1
  # Host codecs + optional batched reads. Default on when headers are present.
  SHAKTI_WITH_ZSTD ?= 1
  SHAKTI_WITH_SNAPPY ?= 1
  SHAKTI_WITH_LIBURING ?= 1
  SHAKTI_WITH_LIBAIO ?= 1
  ZSTD_HEADER := $(firstword $(wildcard /usr/include/zstd.h /opt/homebrew/include/zstd.h /usr/local/include/zstd.h))
  SNAPPY_HEADER := $(firstword $(wildcard /usr/include/snappy-c.h /opt/homebrew/include/snappy-c.h /usr/local/include/snappy-c.h))
  LIBURING_HEADER := $(firstword $(wildcard /usr/include/liburing.h /usr/local/include/liburing.h /opt/homebrew/include/liburing.h))
  LIBAIO_HEADER := $(firstword $(wildcard /usr/include/libaio.h /usr/local/include/libaio.h))
  ifeq ($(SHAKTI_WITH_ZSTD),1)
    ifneq ($(ZSTD_HEADER),)
      CFLAGS += -DSHAKTI_HAVE_ZSTD=1
      ifneq ($(filter /opt/homebrew/% /usr/local/%,$(ZSTD_HEADER)),)
        CFLAGS += -I$(dir $(ZSTD_HEADER))
        LDFLAGS += -L$(dir $(ZSTD_HEADER))../lib -lzstd
      else
        LDFLAGS += -lzstd
      endif
    endif
  endif
  ifeq ($(SHAKTI_WITH_SNAPPY),1)
    ifneq ($(SNAPPY_HEADER),)
      CFLAGS += -DSHAKTI_HAVE_SNAPPY=1
      ifneq ($(filter /opt/homebrew/% /usr/local/%,$(SNAPPY_HEADER)),)
        CFLAGS += -I$(dir $(SNAPPY_HEADER))
        LDFLAGS += -L$(dir $(SNAPPY_HEADER))../lib -lsnappy
      else
        LDFLAGS += -lsnappy
      endif
    endif
  endif
  ifeq ($(SHAKTI_WITH_LIBURING),1)
    ifneq ($(LIBURING_HEADER),)
      CFLAGS += -DSHAKTI_HAVE_LIBURING=1
      ifneq ($(filter /opt/homebrew/% /usr/local/%,$(LIBURING_HEADER)),)
        CFLAGS += -I$(dir $(LIBURING_HEADER))
        LDFLAGS += -L$(dir $(LIBURING_HEADER))../lib -luring
      else
        LDFLAGS += -luring
      endif
    endif
  endif
  ifeq ($(SHAKTI_WITH_LIBAIO),1)
    ifneq ($(LIBAIO_HEADER),)
      CFLAGS += -DSHAKTI_HAVE_LIBAIO=1
      ifneq ($(filter /usr/local/%,$(LIBAIO_HEADER)),)
        CFLAGS += -I$(dir $(LIBAIO_HEADER))
        LDFLAGS += -L$(dir $(LIBAIO_HEADER))../lib -laio
      else
        LDFLAGS += -laio
      endif
    endif
  endif
  ifeq ($(SHAKTI_HDB),1)
    CFLAGS += -DSHAKTI_HAVE_HDB=1
  endif
  ifeq ($(SHAKTI_HLD),1)
    CFLAGS += -DSHAKTI_HAVE_HLD=1
  endif
endif

ifeq ($(UNAME_S),Linux)
  ifeq ($(SHAKTI_SYNTH),1)
    SYNTH_LDFLAGS := -lX11 -lpthread
    ifneq ($(wildcard /usr/include/alsa/asoundlib.h),)
      SYNTH_LDFLAGS += -lasound
    endif
  endif
  ifeq ($(SHAKTI_GFX),1)
    GFX_LDFLAGS := -lX11
  endif
  ifeq ($(SHAKTI_MIDI),1)
    MIDI_LDFLAGS := -lpthread
    ifneq ($(wildcard /usr/include/alsa/asoundlib.h),)
      MIDI_LDFLAGS += -lasound
    endif
  endif
endif

ifeq ($(UNAME_S),Darwin)
  ifeq ($(SHAKTI_SYNTH),1)
    SYNTH_LDFLAGS := -framework Cocoa -framework AudioToolbox -framework CoreAudio -framework CoreFoundation
    SYNTH_OBJC_FLAGS := -x objective-c -O2 -g -Wall -std=gnu11 -fobjc-arc -DSHAKTI_HAVE_SYNTH=1 -DSHAKTI_STANDALONE=1 \
	-I$(BUILD) -Isrc
    ifeq ($(SHAKTI_USE_ACCELERATE),1)
      SYNTH_OBJC_FLAGS += -DSHAKTI_USE_ACCELERATE=1
    endif
    OBJC ?= clang
  endif
  ifeq ($(SHAKTI_GFX),1)
    GFX_LDFLAGS := -framework Cocoa
    GFX_OBJC_FLAGS := -x objective-c -O2 -g -Wall -std=gnu11 -fobjc-arc -DSHAKTI_HAVE_GFX=1 -DSHAKTI_STANDALONE=1 \
	-I$(BUILD) -Isrc
    OBJC ?= clang
  endif
  ifeq ($(SHAKTI_MIDI),1)
    MIDI_LDFLAGS := -framework CoreMIDI -framework CoreFoundation
  endif
endif

# Explicit hardening (do not rely on distro compiler defaults). Disable with
# SHAKTI_HARDEN=0. Pass extra flags via EXTRA_CFLAGS / EXTRA_LDFLAGS (appended
# last) instead of overriding CFLAGS, which would drop these and -O2.
SHAKTI_HARDEN ?= 1
FORTIFY_LEVEL ?= 2
ifeq ($(SHAKTI_HARDEN),1)
  HARDEN_CFLAGS := -fstack-protector-strong -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=$(FORTIFY_LEVEL)
  HARDEN_LDFLAGS :=
  ifeq ($(UNAME_S),Linux)
    HARDEN_CFLAGS += -fPIE
    HARDEN_LDFLAGS += -pie -Wl,-z,relro,-z,now,-z,noexecstack
  endif
  CFLAGS += $(HARDEN_CFLAGS)
  LDFLAGS += $(HARDEN_LDFLAGS)
endif
CFLAGS += $(EXTRA_CFLAGS)
LDFLAGS += $(EXTRA_LDFLAGS)

$(BUILD)/shakti_version.h: src/VERSION
	@mkdir -p $(BUILD)
	@sed 's/.*/#define SHAKTI_PKG_VERSION "&"/' src/VERSION > $@

ifeq ($(SHAKTI_TALK),1)
$(BUILD)/talk.o: src/talk.c src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
ifeq ($(UNAME_S),Darwin)
	$(OBJC) $(TALK_OBJC_FLAGS) -c -o $@ src/talk.c
else
	$(CC) $(CFLAGS) -c -o $@ src/talk.c
endif
endif

ifeq ($(SHAKTI_SYNTH),1)
$(BUILD)/synth.o: src/synth.c src/synth_ui.c src/fb_present.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/synth.c

$(BUILD)/synth_ui.o: src/synth_ui.c src/synth_ui.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ src/synth_ui.c
endif

ifeq ($(SHAKTI_GFX),1)
$(BUILD)/gfx.o: src/gfx.c src/gfx.h src/gfx_platform.h src/fb_present.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/gfx.c
endif

ifeq ($(SHAKTI_SONICPI),1)
$(BUILD)/sonicpi.o: src/sonicpi.c src/sonicpi.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/sonicpi.c
endif

ifeq ($(SHAKTI_DSP),1)
$(BUILD)/dsp.o: src/dsp.c src/dsp.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/dsp.c
endif

ifeq ($(SHAKTI_STEM),1)
$(BUILD)/stem.o: src/stem.c src/stem.h src/stem_stats.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/stem.c

$(BUILD)/stem_stats.o: src/stem_stats.c src/stem_stats.h src/vec_kernels.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ src/stem_stats.c
endif

ifeq ($(SHAKTI_PDF),1)
$(BUILD)/pdf.o: src/pdf.c src/pdf.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/pdf.c
endif

ifeq ($(SHAKTI_MIDI),1)
$(BUILD)/midi.o: src/midi.c src/midi.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/midi.c
endif

ifeq ($(SHAKTI_IEFS),1)
$(BUILD)/codec.o: src/codec.c src/codec.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/codec.c

$(BUILD)/iefs_io.o: src/iefs_io.c src/iefs_io.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ src/iefs_io.c

$(BUILD)/iefs_format.o: src/iefs_format.c src/iefs_format.h src/iefs_io.h src/iefs_map.h src/codec.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/iefs_format.c

$(BUILD)/iefs_map.o: src/iefs_map.c src/iefs_map.h src/iefs_format.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/iefs_map.c

ifeq ($(SHAKTI_HDB),1)
$(BUILD)/hdb.o: src/hdb.c src/hdb.h src/iefs_format.h src/iefs_map.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/hdb.c
endif

ifeq ($(SHAKTI_HLD),1)
$(BUILD)/hld.o: src/hld.c src/hld.h src/codec.h src/iefs_format.h src/iefs_io.h src/shakti.h src/a.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/hld.c
endif
endif

ifeq ($(UNAME_S),Darwin)
ifeq ($(SHAKTI_SYNTH),1)
$(BUILD)/synth_mac.o: src/synth_mac.m src/fb_present.h $(BUILD)/shakti_version.h | $(BUILD)
	$(OBJC) $(SYNTH_OBJC_FLAGS) -c -o $@ src/synth_mac.m
endif
ifeq ($(SHAKTI_GFX),1)
$(BUILD)/gfx_mac.o: src/gfx_mac.m src/fb_present.h $(BUILD)/shakti_version.h | $(BUILD)
	$(OBJC) $(GFX_OBJC_FLAGS) -c -o $@ src/gfx_mac.m
endif
endif

ifeq ($(UNAME_S),Linux)
ifeq ($(SHAKTI_GFX),1)
$(BUILD)/gfx_x11.o: src/gfx_x11.c src/gfx_platform.h src/gfx.h $(BUILD)/shakti_version.h | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/gfx_x11.c
endif
endif

SYNTH_MAC_OBJ := $(if $(and $(filter Darwin,$(UNAME_S)),$(filter 1,$(SHAKTI_SYNTH))),$(BUILD)/synth_mac.o)
GFX_MAC_OBJ := $(if $(and $(filter Darwin,$(UNAME_S)),$(filter 1,$(SHAKTI_GFX))),$(BUILD)/gfx_mac.o)
GFX_X11_OBJ := $(if $(and $(filter Linux,$(UNAME_S)),$(filter 1,$(SHAKTI_GFX))),$(BUILD)/gfx_x11.o)
SONICPI_OBJ := $(if $(filter 1,$(SHAKTI_SONICPI)),$(BUILD)/sonicpi.o)
DSP_OBJ := $(if $(filter 1,$(SHAKTI_DSP)),$(BUILD)/dsp.o)
STEM_OBJ := $(if $(filter 1,$(SHAKTI_STEM)),$(BUILD)/stem.o $(BUILD)/stem_stats.o)
PDF_OBJ := $(if $(filter 1,$(SHAKTI_PDF)),$(BUILD)/pdf.o)
MIDI_OBJ := $(if $(filter 1,$(SHAKTI_MIDI)),$(BUILD)/midi.o)
IEFS_OBJ := $(if $(filter 1,$(SHAKTI_IEFS)),$(BUILD)/codec.o $(BUILD)/iefs_io.o $(BUILD)/iefs_format.o $(BUILD)/iefs_map.o)
HDB_OBJ := $(if $(and $(filter 1,$(SHAKTI_IEFS)),$(filter 1,$(SHAKTI_HDB))),$(BUILD)/hdb.o)
HLD_OBJ := $(if $(and $(filter 1,$(SHAKTI_IEFS)),$(filter 1,$(SHAKTI_HLD))),$(BUILD)/hld.o)

$(BUILD):
	@mkdir -p $@

all: build
build: shakti

# PATH-friendly name at repo root (workspace dir on PATH finds ./shakti).
# LGPL static-link guard (scan M5).
SHAKTI_STATIC_REQUESTED := $(filter -static -static-pie,$(CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS))
SHAKTI_LGPL_LIBS := $(filter -lasound -laio,$(LDFLAGS) $(SYNTH_LDFLAGS) $(MIDI_LDFLAGS))
ifneq ($(SHAKTI_STATIC_REQUESTED),)
ifneq ($(SHAKTI_LGPL_LIBS),)
ifneq ($(SHAKTI_ALLOW_LGPL_STATIC),1)
$(error static build ($(SHAKTI_STATIC_REQUESTED)) would link LGPL libraries ($(SHAKTI_LGPL_LIBS)); rebuild dynamic, disable the optional component, or set SHAKTI_ALLOW_LGPL_STATIC=1 with relink materials)
endif
endif
endif

# The real binary stays under $(BUILD)/; ./shakti is a relative symlink.
shakti: $(SHAKTI)
	@if [ -e shakti ] && [ ! -L shakti ]; then \
	  if [ -d shakti ]; then \
	    echo "error: ./shakti is a directory (stale build tree). Run: rm -rf shakti/" >&2; exit 1; \
	  fi; \
	  echo "error: ./shakti exists and is not a symlink to $(SHAKTI). Remove it first." >&2; exit 1; \
	fi
	ln -sfn $(SHAKTI) shakti

$(SHAKTI): $(BUILD)/shakti_version.h src/a.h src/shakti.h src/shakti_internal.h $(LANG_STANDALONE) $(LIBSRCS_STANDALONE) $(if $(filter 1,$(SHAKTI_TALK)),$(BUILD)/talk.o) $(if $(filter 1,$(SHAKTI_SYNTH)),$(BUILD)/synth.o $(BUILD)/synth_ui.o) $(SYNTH_MAC_OBJ) $(if $(filter 1,$(SHAKTI_GFX)),$(BUILD)/gfx.o) $(GFX_MAC_OBJ) $(GFX_X11_OBJ) $(SONICPI_OBJ) $(DSP_OBJ) $(STEM_OBJ) $(PDF_OBJ) $(MIDI_OBJ) $(IEFS_OBJ) $(HDB_OBJ) $(HLD_OBJ) | $(BUILD)
	$(CC) $(CFLAGS) -DSHAKTI_STANDALONE=1 -o $@ $(LIBSRCS_STANDALONE) $(LANG_STANDALONE) $(if $(filter 1,$(SHAKTI_TALK)),$(BUILD)/talk.o) $(if $(filter 1,$(SHAKTI_SYNTH)),$(BUILD)/synth.o $(BUILD)/synth_ui.o) $(SYNTH_MAC_OBJ) $(if $(filter 1,$(SHAKTI_GFX)),$(BUILD)/gfx.o) $(GFX_MAC_OBJ) $(GFX_X11_OBJ) $(SONICPI_OBJ) $(DSP_OBJ) $(STEM_OBJ) $(PDF_OBJ) $(MIDI_OBJ) $(IEFS_OBJ) $(HDB_OBJ) $(HLD_OBJ) $(LDFLAGS) $(IPC_LDFLAGS) $(TLS_LDFLAGS) $(if $(filter 1,$(SHAKTI_TALK)),$(TALK_LDFLAGS)) $(if $(filter 1,$(SHAKTI_SYNTH)),$(SYNTH_LDFLAGS)) $(if $(filter 1,$(SHAKTI_GFX)),$(GFX_LDFLAGS)) $(if $(filter 1,$(SHAKTI_MIDI)),$(MIDI_LDFLAGS))

# Optional JNI object for Java/Android hosts.
# Lives under $(BUILD)/ so `make test` does not drop a .o in the repo root.
$(BUILD)/shakti_jni.o: src/shakti_jni.c src/a.h | $(BUILD)
	$(CC) $(CFLAGS) -fPIC $(JNI_CFLAGS) -DSHAKTI_STANDALONE=1 -c -o $@ src/shakti_jni.c
shakti_jni.o: $(BUILD)/shakti_jni.o

SHAKTI_LIB_DIR := lib
SHAKTI_TESTS := $(wildcard tests/*.ie)
PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin

ifneq ($(wildcard tools/iefs_pack_cvec.c),)
$(BUILD)/iefs_pack_cvec: tools/iefs_pack_cvec.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ tools/iefs_pack_cvec.c

iefs-pack-cvec: $(BUILD)/iefs_pack_cvec

record-showcase: prod $(BUILD)/iefs_pack_cvec
	bash tools/record_showcase.sh
endif

# iOS Simulator static library. A separate recipe so the desktop Darwin flags
# (libomp, Accelerate, AudioToolbox, Homebrew OpenSSL) are not inherited.
IOS_SIM_DIR := $(BUILD)/ios-sim
IOS_SIM_LIB := $(IOS_SIM_DIR)/libshakti-ios.a
IOS_SIM_SRCS := \
	src/alloc.c src/value.c src/env.c src/lex.c src/ast.c src/parse.c \
	src/vec_ops.c src/eval.c src/eval_each.c src/import.c src/repl.c \
	src/shakti_lang.c src/builtin.c src/table_sql.c src/mat_simd.c \
	src/vec_kernels.c src/fb_present.c \
	src/methods.c src/str_ops.c src/stdlib.c src/json_parse.c src/table_io.c src/table_xml.c \
	src/input.c src/rest.c src/graph.c src/machine.c src/pcm.c src/subprocess.c \
	src/shakti_ios.c

ios-sim: $(IOS_SIM_LIB)

$(IOS_SIM_LIB): $(IOS_SIM_SRCS) src/a.h src/shakti.h src/shakti_internal.h src/shakti_ios.h
	@set -e; \
	sdk=$$(xcrun --sdk iphonesimulator --show-sdk-path 2>/dev/null || true); \
	cc=$$(xcrun --sdk iphonesimulator -f clang 2>/dev/null || true); \
	if [ -z "$$sdk" ] || [ -z "$$cc" ]; then \
	  echo "ios-sim: iphonesimulator SDK not found (install Xcode)" >&2; \
	  exit 1; \
	fi; \
	arch=$$(uname -m); \
	case "$$arch" in arm64|x86_64) ;; *) arch=arm64 ;; esac; \
	rm -rf $(IOS_SIM_DIR)/objs; \
	mkdir -p $(IOS_SIM_DIR)/objs; \
	for src in $(IOS_SIM_SRCS); do \
	  base=$$(basename "$$src" .c); \
	  "$$cc" -isysroot "$$sdk" -target "$$arch-apple-ios16.0-simulator" \
	    -O2 -g -std=gnu11 -D_GNU_SOURCE -D__IOS__ -DSHAKTI_STANDALONE=1 \
	    -Isrc \
	    -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare \
	    -Wno-unused-result -Wno-missing-field-initializers \
	    -c -o "$(IOS_SIM_DIR)/objs/$$base.o" "$$src"; \
	done; \
	libtool -static -o $@ $(IOS_SIM_DIR)/objs/*.o; \
	echo "ios-sim $@"

.PHONY: all build test clean prod prod-size prod-speed dist clean-shakti-artifacts install uninstall shakti_jni.o iefs-pack-cvec record-showcase wasm ios-sim

test: shakti
	@export SHAKTI_LIB=$$PWD/$(SHAKTI_LIB_DIR); \
	fail=0; \
	for src in 'assert 1 = 2' 'assert 1 < 0' 'assert 1 > 1' 'assert 1 != 1' 'assert 1 <= 0' 'assert 1 >= 2' 'assert type(1) = "str"' 'assert(1 = 2)'; do \
	  set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	  if [ $$rc -eq 0 ]; then echo "FAIL: $$src — expected AssertionError, got exit 0" >&2; fail=1; \
	  elif ! printf '%s\n' "$$out" | grep -q AssertionError; then echo "FAIL: $$src — no AssertionError" >&2; fail=1; \
	  else echo "ok: $$src (AssertionError)"; fi; \
	done; \
	for src in 'assert 1 = 1' 'assert 0 < 1' 'assert type(1) = "int"' 'assert(1 = 1)'; do \
	  set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	  if [ $$rc -ne 0 ]; then echo "FAIL: $$src — expected exit 0, got $$rc" >&2; echo "$$out" >&2; fail=1; \
	  else echo "ok: $$src"; fi; \
	done; \
	dump=`$(SHAKTI) --parse-dump -c 'assert 1 = 2' 2>/dev/null || true`; \
	case "$$dump" in \
	  *'(call `assert (n8 '*) echo "ok: parse-dump assert 1 = 2 is a call of a comparison";; \
	  *) echo "FAIL: parse-dump unexpected AST: $$dump" >&2; fail=1;; \
	esac; \
	[ $$fail -eq 0 ] || exit 1
	@export SHAKTI_LIB=$$PWD/$(SHAKTI_LIB_DIR); \
	fail=0; \
	src=`printf '%s\n' \
	  'assert int("05") = 5' \
	  'assert int("08") = 8' \
	  'assert int("  12  ") = 12' \
	  'assert int("-08") = -8' \
	  'assert int("+0x10") = 16' \
	  'assert int("0o10") = 8' \
	  'assert int("0b10") = 2' \
	  'assert int("0X10") = 16' \
	  'assert type(int("12a")) = "error"' \
	  'assert type(int("0o")) = "error"' \
	  'assert type(int("08x")) = "error"' \
	  'assert type(int("0x 10")) = "error"' \
	  'assert type(int("0x-10")) = "error"' \
	  'assert type(int("0x+10")) = "error"' \
	  'assert type(int("0x0x10")) = "error"' \
	  'assert type(int("0o-7")) = "error"' \
	  'assert type(int("0b0b10")) = "error"' \
	  'assert type(int("0b0B10")) = "error"'`; \
	set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	if [ $$rc -ne 0 ]; then echo "FAIL: int() string base" >&2; echo "$$out" >&2; fail=1; else echo "ok: int() string base"; fi; \
	src=`printf '%s\n' \
	  'import sql' \
	  'cust : table(cid:[1, 2, 3], name:["ann", "bob", "cy"])' \
	  'ord1 : table(cid:[2, 3, 4], oid:[100, 101, 102])' \
	  'ord2 : table(cid:[2, 3, 4, 4], oid:[100, 101, 102, 103])' \
	  'j1 : cust,ord1' \
	  'j2 : cust,ord2' \
	  'assert j1.name = ["bob", "cy"]' \
	  'assert j2.name = ["bob", "cy"]' \
	  'l : table(time:[1, 5, 9], x:[10, 20, 30])' \
	  'rt : table(time:[2, 6, 8], y:["a", "b", "c"])' \
	  'comma : l,rt' \
	  'assert len(comma.x) = 0' \
	  'aj : l asof rt' \
	  'assert aj.y = [None, "a", "c"]' \
	  'a : table(k:[1, 2, 3], x:[10, 20, 30])' \
	  'b : table(k:[2, 2, 3], y:["b1", "b2", "c"])' \
	  'sy : select y from a,b' \
	  'sx : select sum x by k from a,b' \
	  'sw : select from a,b where y = "c"' \
	  'assert sy.y = ["b1", "b2", "c"]' \
	  'assert sx.x = [40, 30]' \
	  'assert sw.k = [3]' \
	  'assert type(eval("select from a where x > 15, k < 3")) = "error"' \
	  'item : table(sku:["BKY1", "BKY1", "COL2"], qty:[1, 2, 3], unit_price:[2.5, 10.0, 2.5])' \
	  'sm : select sum (qty * unit_price) from item' \
	  'sp : select spent: sum qty from item' \
	  'wh : select qty from item where (qty > 1) & (sku = "BKY1")' \
	  'ng : select sku from item where not (qty > 1)' \
	  'assert sm.sum = [30.0]' \
	  'assert sp.spent = [6]' \
	  'assert wh.qty = [2]' \
	  'assert ng.sku = ["BKY1"]' \
	  'e : select nosuch from item' \
	  'assert type(head(e)) = "error"' \
	  'top : select count sku by sku from item order by count_sku desc limit 1' \
	  'assert top.sku = ["BKY1"]'`; \
	set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	if [ $$rc -ne 0 ]; then echo "FAIL: sql join and select" >&2; echo "$$out" >&2; fail=1; else echo "ok: sql join and select"; fi; \
	[ $$fail -eq 0 ] || exit 1
	@export SHAKTI_LIB=$$PWD/$(SHAKTI_LIB_DIR); \
	fail=0; \
	src=`printf '%s\n' 'import stem' 'ident : stem.si_sdr([1.0, 0.0, -1.0], [1.0, 0.0, -1.0])' 'assert(ident > 40.0)'`; \
	set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	if [ $$rc -ne 0 ]; then echo "FAIL: stem.si_sdr identity" >&2; echo "$$out" >&2; fail=1; else echo "ok: stem.si_sdr identity"; fi; \
	wav=`mktemp /tmp/shakti_stem_canary_XXXXXX`; \
	src=`printf '%s\n' 'import stem' 'src : [0.0, 0.5, -0.5, 0.25]' "stem.write_wav(\"$$wav\", src, 44100, \"f32\")" "rf : stem.read_wav(\"$$wav\")" 'assert(rf["n"] = 4)' 'd : rf["samples"][1] - 0.5' 'if d < 0:' '    d : -d' 'assert(d <= 1e-6)'`; rm -f "$$wav"; \
	set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	if [ $$rc -ne 0 ]; then echo "FAIL: stem f32 wav round-trip" >&2; echo "$$out" >&2; fail=1; else echo "ok: stem f32 wav round-trip"; fi; \
	if [ -e /dev/full ]; then \
	  src=`printf '%s\n' 'import stem' 'print(stem.write_wav("/dev/full", [0.1, -0.1, 0.2], 44100, "pcm16"))'`; \
	  set +e; out=`$(SHAKTI) -c "$$src" 2>&1`; rc=$$?; set -e; \
	  if [ $$rc -ne 0 ]; then echo "FAIL: stem write /dev/full" >&2; echo "$$out" >&2; fail=1; \
	  elif ! printf '%s\n' "$$out" | grep -q Error; then echo "FAIL: stem write /dev/full — expected Error" >&2; echo "$$out" >&2; fail=1; \
	  else echo "ok: stem write /dev/full fails"; fi; \
	fi; \
	[ $$fail -eq 0 ] || exit 1
ifneq ($(SHAKTI_TESTS),)
	@for f in $(SHAKTI_TESTS); do \
	  echo "Running $$f..."; case "$$f" in \
	    *synth*|*mac_synth*) SHAKTI_SYNTH_HEADLESS=1 SHAKTI_GFX_SKIP=1 SHAKTI_LIB=$$PWD/$(SHAKTI_LIB_DIR) ./shakti "$$f" || exit 1 ;; \
	    *) SHAKTI_GFX_SKIP=1 SHAKTI_LIB=$$PWD/$(SHAKTI_LIB_DIR) ./shakti "$$f" || exit 1 ;; \
	  esac; \
	done
else
	@echo "test: no tests/*.ie present (ok)"
endif

clean:
	rm -f shakti shakti-standalone *.o *.tmp *.plist
	rm -rf $(BUILD) shakti/ *.dSYM shakti.zip

PROD_RELEASE_CFLAGS := -fstack-protector-strong

# On Apple Silicon, `strip` mutates the Mach-O and invalidates the linker-signed
# ad-hoc code signature, so the kernel SIGKILLs the binary at launch
# ("Code Signature Invalid"). Re-sign ad-hoc after every strip. No-op elsewhere.
ifeq ($(UNAME_S),Darwin)
  MACOS_RESIGN := codesign --force --sign - $(SHAKTI)
else
  MACOS_RESIGN := :
endif

prod: shakti
	strip $(SHAKTI)
	$(MACOS_RESIGN)

# Copy the stripped host binary into the committed per-platform slot.
# Does not run on `make prod` / `make build` — only this target writes build/.
dist: prod
	@if [ -z "$(DIST_OS)" ]; then echo "error: make dist: unknown OS '$(UNAME_S)'" >&2; exit 1; fi
	mkdir -p $(DIST_DIR)
	cp -f $(SHAKTI) $(DIST_BIN)
	chmod 755 $(DIST_BIN)
ifeq ($(UNAME_S),Darwin)
	codesign --force --sign - $(DIST_BIN)
endif
	@echo "dist $(DIST_BIN)"

PROD_SIZE_CFLAGS := $(filter-out -O2 -g,$(CFLAGS)) -Os -DNDEBUG -DSHAKTI_MINSIZE=1 $(PROD_RELEASE_CFLAGS)
PROD_SIZE_LDFLAGS := $(LDFLAGS)

prod-size: CFLAGS := $(PROD_SIZE_CFLAGS)
prod-size: LDFLAGS := $(PROD_SIZE_LDFLAGS)
prod-size: clean-shakti-artifacts shakti
	strip $(SHAKTI)
	$(MACOS_RESIGN)

SHAKTI_PORTABLE_CPU ?= 0
# Linux reports aarch64; macOS reports arm64. Both are 64-bit ARM.
ifeq ($(SHAKTI_PORTABLE_CPU),1)
  ifeq ($(UNAME_M),arm64)
    # Floor for redistributable arm64 builds. Current Xcode clang rejects
    # -mcpu=apple-m5; bump when the toolchain adds it.
    PROD_SPEED_ARCH := -mcpu=apple-m4
  else ifeq ($(UNAME_M),aarch64)
    PROD_SPEED_ARCH := -march=armv8.2-a
  else
    PROD_SPEED_ARCH := -march=x86-64-v2 -mtune=generic
  endif
else
  ifneq (,$(filter arm64 aarch64,$(UNAME_M)))
    # Host tuning. On Apple Silicon, native until clang exposes -mcpu=apple-m5.
    PROD_SPEED_ARCH := -mcpu=native
  else
    PROD_SPEED_ARCH := -march=x86-64-v2 -mtune=native
  endif
endif
PROD_SPEED_CFLAGS := $(filter-out -O2 -g,$(CFLAGS)) -O3 -DNDEBUG $(PROD_RELEASE_CFLAGS) $(PROD_SPEED_ARCH)
PROD_SPEED_LDFLAGS := $(LDFLAGS)
# ObjC units hardcode -O2 -g; mirror C prod-speed so talk/synth/gfx match.
ifneq ($(TALK_OBJC_FLAGS),)
  PROD_SPEED_TALK_OBJC_FLAGS := $(filter-out -O2 -g,$(TALK_OBJC_FLAGS)) -O3 -DNDEBUG $(PROD_RELEASE_CFLAGS) $(PROD_SPEED_ARCH)
endif
ifneq ($(SYNTH_OBJC_FLAGS),)
  PROD_SPEED_SYNTH_OBJC_FLAGS := $(filter-out -O2 -g,$(SYNTH_OBJC_FLAGS)) -O3 -DNDEBUG $(PROD_RELEASE_CFLAGS) $(PROD_SPEED_ARCH)
endif
ifneq ($(GFX_OBJC_FLAGS),)
  PROD_SPEED_GFX_OBJC_FLAGS := $(filter-out -O2 -g,$(GFX_OBJC_FLAGS)) -O3 -DNDEBUG $(PROD_RELEASE_CFLAGS) $(PROD_SPEED_ARCH)
endif

prod-speed: CFLAGS := $(PROD_SPEED_CFLAGS)
prod-speed: LDFLAGS := $(PROD_SPEED_LDFLAGS)
ifneq ($(PROD_SPEED_TALK_OBJC_FLAGS),)
prod-speed: TALK_OBJC_FLAGS := $(PROD_SPEED_TALK_OBJC_FLAGS)
endif
ifneq ($(PROD_SPEED_SYNTH_OBJC_FLAGS),)
prod-speed: SYNTH_OBJC_FLAGS := $(PROD_SPEED_SYNTH_OBJC_FLAGS)
endif
ifneq ($(PROD_SPEED_GFX_OBJC_FLAGS),)
prod-speed: GFX_OBJC_FLAGS := $(PROD_SPEED_GFX_OBJC_FLAGS)
endif
prod-speed: clean-shakti-artifacts shakti
	strip $(SHAKTI)
	$(MACOS_RESIGN)

clean-shakti-artifacts:
	rm -f shakti $(SHAKTI) $(BUILD)/talk.o $(BUILD)/synth.o $(BUILD)/synth_ui.o $(BUILD)/synth_mac.o $(BUILD)/gfx.o $(BUILD)/gfx_mac.o $(BUILD)/gfx_x11.o

# Install a stable PATH entry (symlink → this tree's .build/shakti).
install: shakti
	install -d "$(BINDIR)"
	ln -sfn "$(CURDIR)/$(SHAKTI)" "$(BINDIR)/shakti"
	@echo "installed $(BINDIR)/shakti -> $(CURDIR)/$(SHAKTI)"

uninstall:
	rm -f "$(BINDIR)/shakti"

wasm:
	@test -n "$(SITE)" || { echo 'SITE is required (tree containing site/main.ie): make wasm SITE=/path/to/tree' >&2; exit 1; }
	bash -lc 'source "$$HOME/emsdk/emsdk_env.sh" && $(MAKE) -C web SITE="$(SITE)"'

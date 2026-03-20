## Why

UniMRCP currently lacks a production-ready TTS plugin for Chinese speech synthesis. Users who need Chinese TTS capabilities must implement custom solutions or rely on limited demo plugins. Baidu offers a mature, high-quality TTS WebSocket API that supports multiple Chinese voices, SSML markup, and real-time streaming - making it an ideal integration target for Chinese-language MRCP deployments.

## What Changes

- Add new `baidu-synth` plugin module implementing MRCP Synthesizer resource
- Implement WebSocket client for Baidu TTS API using libwebsockets
- Support SSML markup parsing and forwarding to Baidu API
- Support MRCP SPEAK, STOP, PAUSE, RESUME, SET-PARAMS, GET-PARAMS methods
- Support voice selection (gender, age, name) via MRCP headers
- Support prosody control (rate, volume) via MRCP headers
- Generate SPEAK-COMPLETE events with proper completion cause
- Stream PCM audio to RTP media layer in real-time
- Add configuration parameters for API credentials and default voice settings

## Capabilities

### New Capabilities

- `baidu-tts-synthesis`: Core TTS synthesis capability providing text-to-speech conversion via Baidu WebSocket API, supporting SSML input, voice selection, prosody control, and real-time audio streaming.

### Modified Capabilities

(None - this is a new plugin with no existing capability modifications)

## Impact

**New Code:**
- `plugins/baidu-synth/` - New plugin directory
- `plugins/baidu-synth/src/baidu_synth_engine.c` - Main engine implementation
- `plugins/baidu-synth/src/baidu_synth_channel.c` - Channel state management
- `plugins/baidu-synth/src/baidu_tts_client.c` - WebSocket client for Baidu API
- `plugins/baidu-synth/include/baidu_synth_engine.h` - Public interface

**Build System:**
- `plugins/Makefile.am` - Add SUBDIRS entry for baidu-synth
- `plugins/baidu-synth/CMakeLists.txt` - CMake build configuration
- `plugins/baidu-synth/Makefile.am` - Automake configuration

**Configuration:**
- `conf/unimrcpserver.xml` - Example engine configuration

**Dependencies:**
- `libwebsockets` - WebSocket client library (new external dependency)
- `openssl` - TLS for WSS connections (typically already available)
- `jansson` or `json-c` - JSON parsing (new external dependency)

**APIs:**
- No changes to existing UniMRCP APIs
- New plugin exports: `mrcp_plugin_create`, `mrcp_plugin_version`
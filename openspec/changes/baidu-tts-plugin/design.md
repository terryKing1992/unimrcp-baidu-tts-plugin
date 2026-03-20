## Context

UniMRCP is an open-source MRCP (Media Resource Control Protocol) server that provides a plugin architecture for speech resources. The existing `demo-synth` plugin demonstrates the synthesizer interface but uses pre-recorded audio files rather than actual TTS synthesis.

Baidu TTS provides a WebSocket-based streaming API that:
- Accepts text or SSML input
- Returns PCM audio chunks in real-time
- Supports multiple Chinese voices (male/female, different styles)
- Offers prosody control (rate, pitch, volume)
- Requires API key authentication via token

The plugin must bridge MRCP protocol semantics with Baidu's WebSocket API while maintaining UniMRCP's non-blocking, event-driven architecture.

## Goals / Non-Goals

**Goals:**
- Implement MRCP Synthesizer resource using Baidu TTS WebSocket API
- Support real-time audio streaming from Baidu to RTP media layer
- Handle SSML input and extract the real text sentence, and pass  the extracted text through to Baidu API
- Map MRCP voice/prosody headers to Baidu API parameters
- Provide configurable API credentials and default voice settings
- Maintain non-blocking callbacks as required by UniMRCP plugin contract

**Non-Goals:**
- ASR (speech recognition) - separate plugin
- Voice verification - separate plugin
- Recording resource - separate plugin
- MRCPv1 (RTSP) specific optimizations - focus on MRCPv2
- Grammar processing - TTS doesn't use grammars
- Caching of synthesized audio (future enhancement)
- Connection pooling across channels (future enhancement)

## Decisions

### D1: WebSocket Library - libwebsockets

**Decision:** Use libwebsockets for WebSocket client implementation.

**Rationale:**
- Lightweight C library with minimal dependencies
- Proven stability, widely used in production systems
- Built-in TLS support for WSS connections
- Event-driven architecture compatible with UniMRCP's async model
- No C++ runtime required (unlike Boost.Beast)

**Alternatives Considered:**
- Boost.Beast: Requires C++ and heavy Boost dependencies
- Custom WebSocket over TCP: Too much implementation effort, security risks
- libcurl: Doesn't support WebSocket protocol directly

### D2: Audio Format - Raw PCM

**Decision:** Use raw PCM audio (16-bit, matching negotiated sample rate).

**Rationale:**
- Baidu API returns raw PCM or can be configured for it
- UniMRCP's media layer expects PCM for RTP streaming
- Avoids transcoding overhead
- Demo plugin pattern uses PCM successfully

**Sample Rate Handling:**
- Baidu API: 8000 or 16000 Hz configurable, default use 8000 Hz
- MRCP session negotiates sample rate via SDP
- Plugin will request matching rate from Baidu API based on codec descriptor

### D3: Thread Model - Consumer Task Pattern

**Decision:** Follow demo-synth pattern using apt_consumer_task for async message processing.

**Rationale:**
- Matches existing plugin architecture
- Ensures non-blocking MRCP callbacks
- Provides message queue for SPEAK/STOP/PAUSE operations
- WebSocket I/O can run in task context

**Architecture:**
```
MRCP Thread                 Task Thread
     │                           │
     ├─► process_request()       │
     │   (non-blocking)          │
     │                           │
     ├─► msg_signal() ──────────►│ msg_process()
     │                           │   - WebSocket send/receive
     │                           │   - Audio buffer management
     │                           │
     │   ◄───────────────────────┤ events
     ├─► message_send()          │
```

### D4: SSML Handling - Pass-through with Validation

**Decision:** Validate SSML syntax locally, pass through to Baidu API.

**Rationale:**
- Baidu TTS API supports SSML natively
- No need for SSML-to-proprietary conversion
- Local validation catches errors early (better error responses)
- Plain text also supported for simple use cases

**Implementation:**
- Check for `<speak>` root element to detect SSML
- If plain text, wrap in minimal SSML structure for consistency
- Forward to Baidu API as-is

### D5: Configuration - XML Parameters

**Decision:** Use existing MRCP engine config pattern with `<param>` elements.

**Rationale:**
- Consistent with other UniMRCP plugins
- Supports hot-reload via config file changes
- Familiar to UniMRCP administrators

**Configuration Schema:**
```xml
<engine id="Baidu-TTS-1" name="baidusynth" enable="true">
  <max-channel-count>100</max-channel-count>
  <param name="api-key" value="..."/>
  <param name="secret-key" value="..."/>
  <param name="ws-url" value="wss://tsn.baidu.com/text2audio"/>
  <param name="default-voice" value="0"/>
  <param name="default-rate" value="5"/>
  <param name="default-pitch" value="5"/>
  <param name="default-volume" value="5"/>
  <param name="connect-timeout" value="5000"/>
</engine>
```

## Risks / Trade-offs

### R1: WebSocket Connection Latency
**Risk:** Initial WebSocket connection setup adds latency to first SPEAK request.
**Mitigation:** 
- Establish connection at channel open time (eager connection)
- Reuse connection for multiple SPEAK requests on same channel
- Consider connection pooling in future version

### R2: Network Unavailability
**Risk:** Baidu API may be unreachable due to network issues.
**Mitigation:**
- Implement connection timeout (configurable)
- Return MRCP status code `SERVER_INTERNAL_ERROR` on connection failure
- Log detailed error for troubleshooting
- Consider retry logic with exponential backoff

### R3: Audio Buffer Underrun
**Risk:** Network latency may cause audio buffer to empty during playback.
**Mitigation:**
- Pre-buffer initial audio before starting RTP stream
- Monitor buffer level and pause/resume streaming if needed
- Use SPEAK-COMPLETE with appropriate cause if unrecoverable

### R4: API Rate Limiting
**Risk:** Baidu may rate-limit API calls under heavy load.
**Mitigation:**
- Honor max-channel-count configuration
- Implement request queuing if needed
- Return appropriate error to client when limit reached

### R5: Sample Rate Mismatch
**Risk:** SDP negotiation may select sample rate not optimal for Baidu API.
**Mitigation:**
- Support both 8kHz and 16kHz (Baidu supports both)
- Use codec descriptor from channel to set Baidu API parameter
- Resampling not implemented (defer to future if needed)

## Open Questions

1. **Access Token Refresh:** Baidu API uses OAuth-style tokens that expire. Should token refresh be implemented automatically, or assume long-lived tokens?
   - **Proposed:** Start with API key/secret approach, implement token refresh if required by API behavior.

2. **Error Message Localization:** Should error messages support Chinese localization?
   - **Proposed:** Start with English error messages (standard MRCP practice). Chinese localization can be added if requested.

3. **Multi-region Support:** Baidu has multiple API endpoints for different regions. Should this be configurable?
   - **Proposed:** Make `ws-url` fully configurable, allowing any endpoint.

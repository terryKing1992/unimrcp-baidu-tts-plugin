## ADDED Requirements

### Requirement: Plugin Registration
The plugin SHALL register as an MRCP Synthesizer resource engine with the name `baidusynth`.

#### Scenario: Plugin loads successfully
- **WHEN** UniMRCP server starts with baidusynth plugin enabled
- **THEN** the plugin SHALL be registered and available for MRCP sessions

#### Scenario: Plugin version compatibility
- **WHEN** the plugin is loaded
- **THEN** it SHALL report a compatible version with UniMRCP plugin API version 1.8.0

### Requirement: SPEAK Method Support
The plugin SHALL support the MRCP SPEAK method to convert text or SSML to speech.

#### Scenario: SPEAK with plain text
- **WHEN** a SPEAK request is received with plain text body
- **THEN** the plugin SHALL send the text to Baidu TTS API
- **AND** the plugin SHALL return IN-PROGRESS response
- **AND** the plugin SHALL stream synthesized audio to the RTP media layer

#### Scenario: SPEAK with SSML markup
- **WHEN** a SPEAK request is received with SSML body (content-type: application/ssml+xml)
- **THEN** the plugin SHALL extract the plain text sentence from ssml , and send the text to Baidu TTS API
- **AND** the plugin SHALL return IN-PROGRESS response
- **AND** the plugin SHALL stream synthesized audio to the RTP media layer

#### Scenario: SPEAK request failure
- **WHEN** a SPEAK request fails due to API error
- **THEN** the plugin SHALL retry twice in three seconds, or return SPEAK-COMPLETE event with completion-cause indicating error

### Requirement: STOP Method Support
The plugin SHALL support the MRCP STOP method to halt ongoing synthesis.

#### Scenario: STOP during synthesis
- **WHEN** a STOP request is received while synthesis is in progress
- **THEN** the plugin SHALL stop audio streaming immediately
- **AND** the plugin SHALL close the Baidu WebSocket connection gracefully
- **AND** the plugin SHALL return a STOP response

### Requirement: PAUSE Method Support
The plugin SHALL support the MRCP PAUSE method to pause audio output.

#### Scenario: PAUSE during synthesis
- **WHEN** a PAUSE request is received while synthesis is in progress
- **THEN** the plugin SHALL pause audio output to RTP stream
- **AND** the plugin SHALL return a PAUSE response

### Requirement: RESUME Method Support
The plugin SHALL support the MRCP RESUME method to resume paused audio output.

#### Scenario: RESUME after pause
- **WHEN** a RESUME request is received while synthesis is paused
- **THEN** the plugin SHALL resume audio output to RTP stream
- **AND** the plugin SHALL return a RESUME response

### Requirement: SET-PARAMS Method Support
The plugin SHALL support the MRCP SET-PARAMS method to configure voice parameters.if there is no SET-PARAMS text received, then skip this value-set and use default voice parameters

#### Scenario: SET-PARAMS for voice selection
- **WHEN** a SET-PARAMS request includes voice-name header
- **THEN** the plugin SHALL store the voice name for subsequent SPEAK requests
- **AND** the plugin SHALL return a SET-PARAMS response

#### Scenario: SET-PARAMS for prosody rate
- **WHEN** a SET-PARAMS request includes prosody-rate header
- **THEN** the plugin SHALL store the rate for subsequent SPEAK requests
- **AND** the plugin SHALL return a SET-PARAMS response

#### Scenario: SET-PARAMS for prosody volume
- **WHEN** a SET-PARAMS request includes prosody-volume header
- **THEN** the plugin SHALL store the volume for subsequent SPEAK requests
- **AND** the plugin SHALL return a SET-PARAMS response

### Requirement: GET-PARAMS Method Support
The plugin SHALL support the MRCP GET-PARAMS method to retrieve current voice parameters.

#### Scenario: GET-PARAMS returns current settings
- **WHEN** a GET-PARAMS request is received
- **THEN** the plugin SHALL return current voice-name, prosody-rate, and prosody-volume values

### Requirement: SPEAK-COMPLETE Event
The plugin SHALL generate SPEAK-COMPLETE events when synthesis finishes or fails.

#### Scenario: Normal completion
- **WHEN** synthesis completes normally
- **THEN** the plugin SHALL send SPEAK-COMPLETE event with completion-cause `normal`

#### Scenario: Barge-in completion
- **WHEN** synthesis is interrupted by BARGE-IN-OCCURRED
- **THEN** the plugin SHALL send SPEAK-COMPLETE event with completion-cause `barge-in`

#### Scenario: Error completion
- **WHEN** synthesis fails due to API error
- **THEN** the plugin SHALL send SPEAK-COMPLETE event with appropriate error completion-cause

### Requirement: Audio Stream Integration
The plugin SHALL integrate with UniMRCP's media processing framework for audio streaming.

#### Scenario: Audio stream read callback
- **WHEN** the media framework requests audio frames via read callback
- **THEN** the plugin SHALL provide PCM audio frames from the Baidu synthesis buffer

#### Scenario: Sample rate negotiation
- **WHEN** a channel is created with a specific codec sample rate
- **THEN** the plugin SHALL request matching sample rate from Baidu API (8000 or 16000 Hz)

### Requirement: Configuration Support
The plugin SHALL support configuration via unimrcpserver.xml engine parameters.

#### Scenario: API credentials configuration
- **WHEN** the plugin is configured with api-key and secret-key parameters
- **THEN** the plugin SHALL use these credentials to authenticate with Baidu API

#### Scenario: Default voice configuration
- **WHEN** the plugin is configured with default-voice parameter
- **THEN** the plugin SHALL use this voice for SPEAK requests unless overridden by MRCP headers

#### Scenario: WebSocket URL configuration
- **WHEN** the plugin is configured with ws-url parameter
- **THEN** the plugin SHALL connect to the specified WebSocket endpoint

### Requirement: WebSocket Client Implementation
The plugin SHALL implement a WebSocket client for Baidu TTS API communication.

#### Scenario: WebSocket connection establishment
- **WHEN** a SPEAK request starts synthesis
- **THEN** the plugin SHALL establish a WebSocket connection to Baidu API (if not already connected)

#### Scenario: WebSocket message framing
- **WHEN** sending synthesis requests
- **THEN** the plugin SHALL properly frame messages according to Baidu API protocol

#### Scenario: WebSocket audio reception
- **WHEN** Baidu API sends audio chunks
- **THEN** the plugin SHALL buffer the PCM audio for RTP streaming

### Requirement: Error Handling
The plugin SHALL handle errors gracefully and return appropriate MRCP status codes.

#### Scenario: API connection failure
- **WHEN** WebSocket connection to Baidu API fails
- **THEN** the plugin SHALL return SPEAK-COMPLETE with completion-cause `error`

#### Scenario: Invalid input
- **WHEN** SPEAK request contains invalid SSML
- **THEN** the plugin SHALL return SPEAK-COMPLETE with completion-cause `parse-failure`

#### Scenario: Timeout handling
- **WHEN** synthesis takes longer than recognition-timeout
- **THEN** the plugin SHALL cancel synthesis and return SPEAK-COMPLETE with appropriate cause

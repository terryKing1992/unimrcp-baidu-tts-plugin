## Why

Network instability can cause transient failures when connecting to the Baidu TTS WebSocket API. Without retry logic, these temporary issues result in immediate SPEAK-COMPLETE errors, degrading user experience. Implementing exponential backoff retry ensures resilience against intermittent network problems.

## What Changes

- Add retry logic with exponential backoff for WebSocket connection failures
- Retry up to 2 times before returning error to client
- Add configurable retry parameters (max retries, initial delay, backoff multiplier)
- Track retry state per channel to avoid retrying on non-recoverable errors

## Capabilities

### New Capabilities

- `tts-retry-logic`: Retry mechanism for transient WebSocket connection failures with exponential backoff, ensuring resilience against temporary network issues.

### Modified Capabilities

- `baidu-tts-synthesis`: ADD retry behavior on connection failures; SPEAK requests will retry up to 2 times before failing.

## Impact

**Modified Code:**
- `plugins/baidu-synth/src/baidu_tts_client.c` - Add retry logic in WebSocket connection
- `plugins/baidu-synth/src/baidu_synth_channel.c` - Track retry state, handle retry scenarios

**Configuration:**
- Add new parameters: `retry-max-attempts`, `retry-initial-delay`, `retry-backoff-multiplier`

**Behavior Changes:**
- SPEAK requests may take longer to fail (up to retry delay time)
- Logs will indicate retry attempts for debugging
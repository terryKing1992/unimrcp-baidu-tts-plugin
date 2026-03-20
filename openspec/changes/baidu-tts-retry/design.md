## Context

The baidu-tts-plugin connects to Baidu's TTS WebSocket API over the network. Network issues (timeouts, DNS failures, temporary unavailability) can cause connection failures. Currently, any connection failure immediately returns an error to the MRCP client, even if the failure is transient.

## Goals / Non-Goals

**Goals:**
- Retry WebSocket connection failures with exponential backoff
- Retry up to 2 times (3 total attempts: 1 initial + 2 retries)
- Make retry behavior configurable
- Distinguish between retryable and non-retryable errors

**Non-Goals:**
- Retry on authentication failures (bad credentials are non-retryable)
- Retry on input validation errors
- Connection pooling or persistent connections across channels

## Decisions

### D1: Retry Count - 2 Retries Maximum

**Decision:** Retry up to 2 times (3 total attempts).

**Rationale:**
- User specified 2 retries
- Balances resilience with latency
- Each retry adds delay, so 2 retries keeps total delay reasonable

### D2: Backoff Strategy - Exponential

**Decision:** Use exponential backoff with configurable parameters.

**Rationale:**
- Prevents thundering herd on API recovery
- Gives network/API time to recover
- Standard pattern for distributed systems

**Formula:**
```
delay_n = initial_delay * (multiplier ^ (n-1))
```

**Default Values:**
- `initial-delay`: 1000ms (1 second)
- `backoff-multiplier`: 2.0
- Retry delays: 1s, 2s

### D3: Retryable Errors

**Decision:** Only retry on specific error types.

**Retryable:**
- Connection timeout
- Connection refused
- Network unreachable
- WebSocket close without error (abnormal closure)
- HTTP 5xx errors from server

**Non-Retryable:**
- Authentication failure (invalid API key)
- Invalid request (parse failure, bad parameters)
- Quota exceeded (API limit reached)
- HTTP 4xx errors (client errors)

### D4: Retry State Management

**Decision:** Track retry state in channel structure.

**Rationale:**
- Each channel has independent retry state
- Prevents cross-channel retry interference
- Clear state on successful connection or final failure

## Risks / Trade-offs

### R1: Increased Latency on Failure
**Risk:** Failed requests now take longer (up to 3 seconds with defaults) before error is returned.
**Mitigation:** This is acceptable - users prefer eventual success over fast failure.

### R2: Resource Usage During Retry
**Risk:** Retrying connections consumes resources (memory, file descriptors).
**Mitigation:** 
- Limit max retries to 2
- Clean up resources between retry attempts
- Timeout each connection attempt

### R3: Duplicate Synthesis
**Risk:** If first request succeeds but response is lost, retry could cause double synthesis.
**Mitigation:** 
- Track request ID to detect duplicates
- Baidu API may have idempotency support
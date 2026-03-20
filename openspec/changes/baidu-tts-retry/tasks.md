## 1. Configuration Support

- [ ] 1.1 Add `retry-max-attempts` parameter to engine configuration (default: 2)
- [ ] 1.2 Add `retry-initial-delay` parameter to engine configuration (default: 1000ms)
- [ ] 1.3 Add `retry-backoff-multiplier` parameter to engine configuration (default: 2.0)
- [ ] 1.4 Parse retry configuration in engine open method
- [ ] 1.5 Update example configuration in `conf/unimrcpserver.xml`

## 2. Retry State Management

- [ ] 2.1 Add retry state fields to channel structure (retry_count, last_error, retry_timer)
- [ ] 2.2 Implement retry state initialization on channel create
- [ ] 2.3 Implement retry state reset on successful connection

## 3. Retry Logic Implementation

- [ ] 3.1 Implement function to determine if error is retryable
- [ ] 3.2 Implement exponential backoff delay calculation
- [ ] 3.3 Implement retry timer scheduling using APR timers
- [ ] 3.4 Implement retry attempt execution with WebSocket reconnection
- [ ] 3.5 Enforce maximum retry limit (stop after configured max attempts)

## 4. Error Classification

- [ ] 3.1 Classify connection timeout as retryable
- [ ] 3.2 Classify connection refused as retryable
- [ ] 3.3 Classify network unreachable as retryable
- [ ] 3.4 Classify authentication failure as non-retryable
- [ ] 3.5 Classify quota exceeded as non-retryable
- [ ] 3.6 Classify invalid request as non-retryable

## 5. Logging

- [ ] 5.1 Add log message for retry attempt start (include attempt number, delay)
- [ ] 5.2 Add log message for retry success
- [ ] 5.3 Add log message for retry exhaustion (all attempts failed)
- [ ] 5.4 Add log message for non-retryable error (include reason)

## 6. Testing

- [ ] 6.1 Test retry on simulated connection timeout
- [ ] 6.2 Test retry on simulated connection refused
- [ ] 6.3 Test no retry on authentication failure
- [ ] 6.4 Test successful retry (fail first, succeed second)
- [ ] 6.5 Test all retries exhausted
- [ ] 6.6 Test exponential backoff timing
- [ ] 6.7 Test custom retry configuration parameters
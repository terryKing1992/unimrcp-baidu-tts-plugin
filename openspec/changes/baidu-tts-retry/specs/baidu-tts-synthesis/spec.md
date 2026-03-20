## ADDED Requirements

### Requirement: Connection Retry Behavior
The plugin SHALL retry WebSocket connections on transient failures before reporting errors to the MRCP client.

#### Scenario: SPEAK request retries on transient network failure
- **WHEN** a SPEAK request encounters a transient connection failure
- **THEN** the plugin SHALL attempt up to 2 retries with exponential backoff
- **AND** if a retry succeeds, synthesis SHALL proceed normally
- **AND** if all retries fail, SPEAK-COMPLETE with completion-cause `error` SHALL be returned
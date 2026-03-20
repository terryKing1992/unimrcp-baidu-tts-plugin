## ADDED Requirements

### Requirement: Retry on Transient Connection Failures
The plugin SHALL retry WebSocket connection attempts when transient errors occur.

#### Scenario: Connection timeout triggers retry
- **WHEN** WebSocket connection to Baidu API times out
- **THEN** the plugin SHALL wait for the retry delay period
- **AND** the plugin SHALL attempt to reconnect
- **AND** the retry counter SHALL be incremented

#### Scenario: Maximum retry attempts
- **WHEN** the retry counter reaches the maximum (2 retries)
- **AND** the connection still fails
- **THEN** the plugin SHALL return SPEAK-COMPLETE with completion-cause `error`

#### Scenario: Successful retry
- **WHEN** a connection attempt fails
- **AND** a retry is attempted
- **AND** the retry succeeds
- **THEN** the plugin SHALL proceed with synthesis normally
- **AND** the retry counter SHALL be reset

### Requirement: Exponential Backoff
The plugin SHALL use exponential backoff between retry attempts.

#### Scenario: First retry delay
- **WHEN** the first retry is initiated
- **THEN** the plugin SHALL wait for the initial delay period (default: 1000ms)

#### Scenario: Second retry delay
- **WHEN** the second retry is initiated
- **THEN** the plugin SHALL wait for initial delay multiplied by backoff multiplier (default: 2000ms)

#### Scenario: Configurable backoff parameters
- **WHEN** the plugin is configured with custom retry parameters
- **THEN** the plugin SHALL use the configured delay and multiplier values

### Requirement: Non-Retryable Errors
The plugin SHALL NOT retry on non-retryable errors.

#### Scenario: Authentication failure is not retried
- **WHEN** WebSocket connection fails due to invalid API credentials
- **THEN** the plugin SHALL NOT retry
- **AND** the plugin SHALL return SPEAK-COMPLETE with completion-cause `error` immediately

#### Scenario: Quota exceeded is not retried
- **WHEN** Baidu API returns a quota exceeded error
- **THEN** the plugin SHALL NOT retry
- **AND** the plugin SHALL return SPEAK-COMPLETE with appropriate error cause

### Requirement: Retry Configuration
The plugin SHALL support configuration of retry behavior.

#### Scenario: Configure maximum retry attempts
- **WHEN** the plugin is configured with `retry-max-attempts` parameter
- **THEN** the plugin SHALL use this value as the maximum retry count

#### Scenario: Configure initial delay
- **WHEN** the plugin is configured with `retry-initial-delay` parameter (in milliseconds)
- **THEN** the plugin SHALL use this value for the first retry delay

#### Scenario: Configure backoff multiplier
- **WHEN** the plugin is configured with `retry-backoff-multiplier` parameter
- **THEN** the plugin SHALL use this value to calculate subsequent retry delays

### Requirement: Retry Logging
The plugin SHALL log retry attempts for debugging.

#### Scenario: Log retry attempt
- **WHEN** a retry is initiated
- **THEN** the plugin SHALL log the retry attempt number and delay duration

#### Scenario: Log final failure
- **WHEN** all retry attempts are exhausted
- **THEN** the plugin SHALL log the final error with all attempted retries
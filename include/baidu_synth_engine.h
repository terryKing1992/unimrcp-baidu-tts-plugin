/*
 * Copyright 2008-2015 Arsen Chaloyan
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef BAIDU_SYNTH_ENGINE_H
#define BAIDU_SYNTH_ENGINE_H

#include "mrcp_synth_engine.h"
#include "apt_consumer_task.h"
#include "apt_log.h"

#define BAIDU_SYNTH_ENGINE_TASK_NAME "Baidu Synth Engine"

#define BAIDU_SYNTH_DEFAULT_SAMPLE_RATE 8000
#define BAIDU_SYNTH_MAX_RETRY_ATTEMPTS  2
#define BAIDU_SYNTH_RETRY_INITIAL_DELAY 1000
#define BAIDU_SYNTH_RETRY_BACKOFF_MULT  2.0

typedef struct baidu_synth_engine_t baidu_synth_engine_t;
typedef struct baidu_synth_channel_t baidu_synth_channel_t;
typedef struct baidu_synth_msg_t baidu_synth_msg_t;
typedef struct baidu_synth_config_t baidu_synth_config_t;
typedef struct baidu_audio_buffer_t baidu_audio_buffer_t;

struct baidu_synth_config_t {
    apt_str_t api_key;
    apt_str_t secret_key;
    apt_str_t ws_url;
    apt_str_t default_voice;
    apr_size_t default_rate;
    apr_size_t default_pitch;
    apr_size_t default_volume;
    apr_size_t connect_timeout;
    apr_size_t retry_max_attempts;
    apr_size_t retry_initial_delay;
    double retry_backoff_multiplier;
};

struct baidu_synth_engine_t {
    apt_consumer_task_t    *task;
    baidu_synth_config_t    config;
};

typedef enum {
    BAIDU_SYNTH_MSG_OPEN_CHANNEL,
    BAIDU_SYNTH_MSG_CLOSE_CHANNEL,
    BAIDU_SYNTH_MSG_REQUEST_PROCESS
} baidu_synth_msg_type_e;

struct baidu_synth_msg_t {
    baidu_synth_msg_type_e  type;
    mrcp_engine_channel_t  *channel;
    mrcp_message_t         *request;
};

struct baidu_audio_buffer_t {
    char       *data;
    apr_size_t  size;
    apr_size_t  capacity;
    apr_size_t  read_pos;
    apr_thread_mutex_t *mutex;
};

typedef enum {
    BAIDU_SYNTH_STATE_IDLE,
    BAIDU_SYNTH_STATE_SYNTHESIZING,
    BAIDU_SYNTH_STATE_PAUSED,
    BAIDU_SYNTH_STATE_STOPPING,
    BAIDU_SYNTH_STATE_ERROR
} baidu_synth_state_e;

struct baidu_synth_channel_t {
    baidu_synth_engine_t       *baidu_engine;
    mrcp_engine_channel_t      *channel;
    
    baidu_synth_state_e         state;
    mrcp_message_t             *speak_request;
    mrcp_message_t             *stop_response;
    apt_bool_t                  paused;
    
    baidu_audio_buffer_t       *audio_buffer;
    apr_size_t                  sample_rate;
    
    apt_str_t                   voice_name;
    apr_size_t                  prosody_rate;
    apr_size_t                  prosody_volume;
    
    void                       *ws_client;
    apr_size_t                  retry_count;
    apt_bool_t                  audio_write_complete;
};

apt_bool_t baidu_synth_config_parse(baidu_synth_config_t *config, mrcp_engine_t *engine, apr_pool_t *pool);

baidu_audio_buffer_t* baidu_audio_buffer_create(apr_size_t initial_capacity, apr_pool_t *pool);
void baidu_audio_buffer_destroy(baidu_audio_buffer_t *buffer);
apt_bool_t baidu_audio_buffer_write(baidu_audio_buffer_t *buffer, const char *data, apr_size_t size);
apr_size_t baidu_audio_buffer_read(baidu_audio_buffer_t *buffer, char *data, apr_size_t size);
void baidu_audio_buffer_reset(baidu_audio_buffer_t *buffer);
apr_size_t baidu_audio_buffer_available(baidu_audio_buffer_t *buffer);

#endif
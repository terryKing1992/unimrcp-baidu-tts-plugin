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

#ifndef BAIDU_TTS_CLIENT_H
#define BAIDU_TTS_CLIENT_H

#include "baidu_synth_engine.h"

typedef struct baidu_tts_client_t baidu_tts_client_t;
typedef struct baidu_tts_callbacks_t baidu_tts_callbacks_t;

typedef void (*baidu_tts_on_audio_cb)(void *user_data, const char *audio_data, apr_size_t size);
typedef void (*baidu_tts_on_complete_cb)(void *user_data, int success, const char *error_msg);
typedef void (*baidu_tts_on_error_cb)(void *user_data, const char *error_msg);

struct baidu_tts_callbacks_t {
	baidu_tts_on_audio_cb    on_audio;
	baidu_tts_on_complete_cb on_complete;
	baidu_tts_on_error_cb    on_error;
	void                    *user_data;
};

typedef enum {
	BAIDU_TTS_STATE_DISCONNECTED,
	BAIDU_TTS_STATE_CONNECTING,
	BAIDU_TTS_STATE_CONNECTED,
	BAIDU_TTS_STATE_SYNTHESIZING,
	BAIDU_TTS_STATE_ERROR
} baidu_tts_client_state_e;

struct baidu_tts_client_t {
	baidu_tts_client_state_e  state;
	baidu_synth_config_t     *config;
	baidu_tts_callbacks_t     callbacks;
	
	apr_pool_t               *pool;
	apr_thread_mutex_t       *mutex;
	
	char                     *access_token;
	apr_time_t                token_expire_time;
	
	void                     *lws_context;
	void                     *lws_wsi;
	
	char                     *request_text;
	apr_size_t                sample_rate;
	apr_size_t                voice;
	apr_size_t                rate;
	apr_size_t                volume;
	
	apr_size_t                retry_count;
	apr_size_t                max_retries;
};

baidu_tts_client_t* baidu_tts_client_create(baidu_synth_config_t *config, apr_pool_t *pool);
void baidu_tts_client_destroy(baidu_tts_client_t *client);

apt_bool_t baidu_tts_client_synthesize(baidu_tts_client_t *client,
	const char *text,
	apr_size_t sample_rate,
	apr_size_t voice,
	apr_size_t rate,
	apr_size_t volume);

apt_bool_t baidu_tts_client_stop(baidu_tts_client_t *client);

apt_bool_t baidu_tts_client_is_connected(baidu_tts_client_t *client);

const char* baidu_tts_client_get_error(baidu_tts_client_t *client);

#endif
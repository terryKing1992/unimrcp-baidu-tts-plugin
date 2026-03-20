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

#include "baidu_synth_engine.h"
#include "mrcp_synth_header.h"
#include "mrcp_generic_header.h"
#include <stdlib.h>

MRCP_PLUGIN_LOG_SOURCE_IMPLEMENT(BAIDU_SYNTH_PLUGIN,"BAIDU-SYNTH-PLUGIN")

#define BAIDU_SYNTH_LOG_MARK   APT_LOG_MARK_DECLARE(BAIDU_SYNTH_PLUGIN)

static apt_bool_t baidu_synth_engine_destroy(mrcp_engine_t *engine);
static apt_bool_t baidu_synth_engine_open(mrcp_engine_t *engine);
static apt_bool_t baidu_synth_engine_close(mrcp_engine_t *engine);
static mrcp_engine_channel_t* baidu_synth_engine_channel_create(mrcp_engine_t *engine, apr_pool_t *pool);

static const struct mrcp_engine_method_vtable_t engine_vtable = {
	baidu_synth_engine_destroy,
	baidu_synth_engine_open,
	baidu_synth_engine_close,
	baidu_synth_engine_channel_create
};

MRCP_PLUGIN_VERSION_DECLARE

apt_bool_t baidu_synth_config_parse(baidu_synth_config_t *config, mrcp_engine_t *engine, apr_pool_t *pool)
{
	const char *param_value;
	
	if(!config || !engine) {
		return FALSE;
	}
	
	apt_string_reset(&config->api_key);
	apt_string_reset(&config->secret_key);
	apt_string_reset(&config->ws_url);
	apt_string_reset(&config->default_voice);
	
	config->default_rate = 5;
	config->default_pitch = 5;
	config->default_volume = 5;
	config->connect_timeout = 5000;
	config->retry_max_attempts = BAIDU_SYNTH_MAX_RETRY_ATTEMPTS;
	config->retry_initial_delay = BAIDU_SYNTH_RETRY_INITIAL_DELAY;
	config->retry_backoff_multiplier = BAIDU_SYNTH_RETRY_BACKOFF_MULT;
	
	param_value = mrcp_engine_param_get(engine, "api-key");
	if(param_value) {
		apt_string_assign(&config->api_key, param_value, pool);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: api-key = %s", param_value);
	}
	
	param_value = mrcp_engine_param_get(engine, "secret-key");
	if(param_value) {
		apt_string_assign(&config->secret_key, param_value, pool);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: secret-key = [hidden]");
	}
	
	param_value = mrcp_engine_param_get(engine, "ws-url");
	if(param_value) {
		apt_string_assign(&config->ws_url, param_value, pool);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: ws-url = %s", param_value);
	}
	
	param_value = mrcp_engine_param_get(engine, "default-voice");
	if(param_value) {
		apt_string_assign(&config->default_voice, param_value, pool);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: default-voice = %s", param_value);
	}
	
	param_value = mrcp_engine_param_get(engine, "default-rate");
	if(param_value) {
		config->default_rate = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: default-rate = %d", (int)config->default_rate);
	}
	
	param_value = mrcp_engine_param_get(engine, "default-pitch");
	if(param_value) {
		config->default_pitch = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: default-pitch = %d", (int)config->default_pitch);
	}
	
	param_value = mrcp_engine_param_get(engine, "default-volume");
	if(param_value) {
		config->default_volume = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: default-volume = %d", (int)config->default_volume);
	}
	
	param_value = mrcp_engine_param_get(engine, "connect-timeout");
	if(param_value) {
		config->connect_timeout = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: connect-timeout = %d", (int)config->connect_timeout);
	}
	
	param_value = mrcp_engine_param_get(engine, "retry-max-attempts");
	if(param_value) {
		config->retry_max_attempts = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: retry-max-attempts = %d", (int)config->retry_max_attempts);
	}
	
	param_value = mrcp_engine_param_get(engine, "retry-initial-delay");
	if(param_value) {
		config->retry_initial_delay = (apr_size_t)atoi(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: retry-initial-delay = %d", (int)config->retry_initial_delay);
	}
	
	param_value = mrcp_engine_param_get(engine, "retry-backoff-multiplier");
	if(param_value) {
		config->retry_backoff_multiplier = atof(param_value);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Config: retry-backoff-multiplier = %.1f", config->retry_backoff_multiplier);
	}
	
	return TRUE;
}

MRCP_PLUGIN_DECLARE(mrcp_engine_t*) mrcp_plugin_create(apr_pool_t *pool)
{
	baidu_synth_engine_t *baidu_engine = apr_palloc(pool, sizeof(baidu_synth_engine_t));
	apt_task_t *task;
	apt_task_vtable_t *vtable;
	apt_task_msg_pool_t *msg_pool;

	msg_pool = apt_task_msg_pool_create_dynamic(sizeof(baidu_synth_msg_t), pool);
	baidu_engine->task = apt_consumer_task_create(baidu_engine, msg_pool, pool);
	if(!baidu_engine->task) {
		return NULL;
	}
	
	task = apt_consumer_task_base_get(baidu_engine->task);
	apt_task_name_set(task, BAIDU_SYNTH_ENGINE_TASK_NAME);
	vtable = apt_task_vtable_get(task);
	if(vtable) {
		extern apt_bool_t baidu_synth_msg_process(apt_task_t *task, apt_task_msg_t *msg);
		vtable->process_msg = baidu_synth_msg_process;
	}

	return mrcp_engine_create(
				MRCP_SYNTHESIZER_RESOURCE,
				baidu_engine,
				&engine_vtable,
				pool);
}

static apt_bool_t baidu_synth_engine_destroy(mrcp_engine_t *engine)
{
	baidu_synth_engine_t *baidu_engine = engine->obj;
	if(baidu_engine->task) {
		apt_task_t *task = apt_consumer_task_base_get(baidu_engine->task);
		apt_task_destroy(task);
		baidu_engine->task = NULL;
	}
	return TRUE;
}

static apt_bool_t baidu_synth_engine_open(mrcp_engine_t *engine)
{
	baidu_synth_engine_t *baidu_engine = engine->obj;
	
	baidu_synth_config_parse(&baidu_engine->config, engine, engine->pool);
	
	if(baidu_engine->task) {
		apt_task_t *task = apt_consumer_task_base_get(baidu_engine->task);
		apt_task_start(task);
	}
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Baidu Synth Engine Opened");
	return mrcp_engine_open_respond(engine, TRUE);
}

static apt_bool_t baidu_synth_engine_close(mrcp_engine_t *engine)
{
	baidu_synth_engine_t *baidu_engine = engine->obj;
	if(baidu_engine->task) {
		apt_task_t *task = apt_consumer_task_base_get(baidu_engine->task);
		apt_task_terminate(task, TRUE);
	}
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Baidu Synth Engine Closed");
	return mrcp_engine_close_respond(engine);
}

static apt_bool_t baidu_synth_stream_destroy(mpf_audio_stream_t *stream);
static apt_bool_t baidu_synth_stream_open(mpf_audio_stream_t *stream, mpf_codec_t *codec);
static apt_bool_t baidu_synth_stream_close(mpf_audio_stream_t *stream);
static apt_bool_t baidu_synth_stream_read(mpf_audio_stream_t *stream, mpf_frame_t *frame);

static const mpf_audio_stream_vtable_t audio_stream_vtable = {
	baidu_synth_stream_destroy,
	baidu_synth_stream_open,
	baidu_synth_stream_close,
	baidu_synth_stream_read,
	NULL,
	NULL,
	NULL,
	NULL
};

extern struct mrcp_engine_channel_method_vtable_t channel_vtable;

static mrcp_engine_channel_t* baidu_synth_engine_channel_create(mrcp_engine_t *engine, apr_pool_t *pool)
{
	mpf_stream_capabilities_t *capabilities;
	mpf_termination_t *termination;

	baidu_synth_channel_t *synth_channel = apr_palloc(pool, sizeof(baidu_synth_channel_t));
	synth_channel->baidu_engine = engine->obj;
	synth_channel->state = BAIDU_SYNTH_STATE_IDLE;
	synth_channel->speak_request = NULL;
	synth_channel->stop_response = NULL;
	synth_channel->paused = FALSE;
	synth_channel->audio_buffer = NULL;
	synth_channel->sample_rate = BAIDU_SYNTH_DEFAULT_SAMPLE_RATE;
	synth_channel->ws_client = NULL;
	synth_channel->retry_count = 0;
	synth_channel->prosody_rate = synth_channel->baidu_engine->config.default_rate;
	synth_channel->prosody_volume = synth_channel->baidu_engine->config.default_volume;
	apt_string_reset(&synth_channel->voice_name);
	synth_channel->audio_write_complete = FALSE;
	
	capabilities = mpf_source_stream_capabilities_create(pool);
	mpf_codec_capabilities_add(
			&capabilities->codecs,
			MPF_SAMPLE_RATE_8000 | MPF_SAMPLE_RATE_16000,
			"LPCM");

	termination = mrcp_engine_audio_termination_create(
			synth_channel,
			&audio_stream_vtable,
			capabilities,
			pool);

	synth_channel->channel = mrcp_engine_channel_create(
			engine,
			&channel_vtable,
			synth_channel,
			termination,
			pool);

	return synth_channel->channel;
}

static apt_bool_t baidu_synth_stream_destroy(mpf_audio_stream_t *stream)
{
	return TRUE;
}

static apt_bool_t baidu_synth_stream_open(mpf_audio_stream_t *stream, mpf_codec_t *codec)
{
	baidu_synth_channel_t *synth_channel = stream->obj;
	synth_channel->sample_rate = stream->rx_descriptor->sampling_rate;
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, "Audio stream opened, sample rate: %d Hz", 
		(int)synth_channel->sample_rate);
	return TRUE;
}

static apt_bool_t baidu_synth_stream_close(mpf_audio_stream_t *stream)
{
	baidu_synth_channel_t *synth_channel = stream->obj;
	if(synth_channel->audio_buffer) {
		baidu_audio_buffer_destroy(synth_channel->audio_buffer);
		synth_channel->audio_buffer = NULL;
	}
	return TRUE;
}

static apt_bool_t baidu_synth_stream_read(mpf_audio_stream_t *stream, mpf_frame_t *frame)
{
	baidu_synth_channel_t *synth_channel = stream->obj;
	
	if(synth_channel->stop_response) {
		mrcp_engine_channel_message_send(synth_channel->channel, synth_channel->stop_response);
		synth_channel->stop_response = NULL;
		synth_channel->speak_request = NULL;
		synth_channel->paused = FALSE;
		synth_channel->state = BAIDU_SYNTH_STATE_IDLE;
		synth_channel->audio_write_complete = FALSE;
		
		if(synth_channel->audio_buffer) {
			baidu_audio_buffer_reset(synth_channel->audio_buffer);
		}
		return TRUE;
	}

	if(synth_channel->state == BAIDU_SYNTH_STATE_SYNTHESIZING && 
	   synth_channel->paused == FALSE && 
	   synth_channel->audio_buffer) {
		
		apr_size_t available = baidu_audio_buffer_available(synth_channel->audio_buffer);
		apr_size_t requested = frame->codec_frame.size;
		
		if(available >= requested) {
			baidu_audio_buffer_read(synth_channel->audio_buffer, 
				(char*)frame->codec_frame.buffer, requested);
			frame->type |= MEDIA_FRAME_TYPE_AUDIO;
		}
		else if(available > 0) {
			memset(frame->codec_frame.buffer, 0, requested);
			baidu_audio_buffer_read(synth_channel->audio_buffer,
				(char*)frame->codec_frame.buffer, available);
			frame->type |= MEDIA_FRAME_TYPE_AUDIO;
		}
		else {
			if(synth_channel->audio_write_complete == TRUE) {
				apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
					"Audio playback completed, sending SPEAK-COMPLETE");
				extern void baidu_synth_channel_speak_complete(baidu_synth_channel_t *synth_channel, 
					mrcp_synth_completion_cause_e cause);
				baidu_synth_channel_speak_complete(synth_channel, SYNTHESIZER_COMPLETION_CAUSE_NORMAL);
				synth_channel->audio_write_complete = FALSE;
			}
			memset(frame->codec_frame.buffer, 0, requested);
		}
	}
	else {
		memset(frame->codec_frame.buffer, 0, frame->codec_frame.size);
	}

	return TRUE;
}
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
#include "baidu_tts_client.h"
#include "mrcp_synth_header.h"
#include "mrcp_generic_header.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

extern apt_log_source_t *BAIDU_SYNTH_PLUGIN;

#define BAIDU_SYNTH_LOG_MARK   APT_LOG_MARK_DECLARE(BAIDU_SYNTH_PLUGIN)

static apt_bool_t baidu_synth_channel_destroy(mrcp_engine_channel_t *channel);
static apt_bool_t baidu_synth_channel_open(mrcp_engine_channel_t *channel);
static apt_bool_t baidu_synth_channel_close(mrcp_engine_channel_t *channel);
static apt_bool_t baidu_synth_channel_request_process(mrcp_engine_channel_t *channel, mrcp_message_t *request);

const struct mrcp_engine_channel_method_vtable_t channel_vtable = {
	baidu_synth_channel_destroy,
	baidu_synth_channel_open,
	baidu_synth_channel_close,
	baidu_synth_channel_request_process
};

static apt_bool_t baidu_synth_channel_destroy(mrcp_engine_channel_t *channel)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	if(synth_channel->audio_buffer) {
		baidu_audio_buffer_destroy(synth_channel->audio_buffer);
		synth_channel->audio_buffer = NULL;
	}
	return TRUE;
}

static apt_bool_t baidu_synth_channel_open(mrcp_engine_channel_t *channel)
{
	extern apt_bool_t baidu_synth_msg_signal(baidu_synth_msg_type_e type, mrcp_engine_channel_t *channel, mrcp_message_t *request);
	return baidu_synth_msg_signal(BAIDU_SYNTH_MSG_OPEN_CHANNEL, channel, NULL);
}

static apt_bool_t baidu_synth_channel_close(mrcp_engine_channel_t *channel)
{
	extern apt_bool_t baidu_synth_msg_signal(baidu_synth_msg_type_e type, mrcp_engine_channel_t *channel, mrcp_message_t *request);
	return baidu_synth_msg_signal(BAIDU_SYNTH_MSG_CLOSE_CHANNEL, channel, NULL);
}

static apt_bool_t baidu_synth_channel_request_process(mrcp_engine_channel_t *channel, mrcp_message_t *request)
{
	extern apt_bool_t baidu_synth_msg_signal(baidu_synth_msg_type_e type, mrcp_engine_channel_t *channel, mrcp_message_t *request);
	return baidu_synth_msg_signal(BAIDU_SYNTH_MSG_REQUEST_PROCESS, channel, request);
}

static char* baidu_extract_text_from_ssml(apr_pool_t *pool, const char *ssml, apr_size_t len)
	__attribute__((unused));
void baidu_synth_channel_speak_complete(baidu_synth_channel_t *synth_channel, 
	mrcp_synth_completion_cause_e cause);

static void baidu_tts_on_audio_callback(void *user_data, const char *audio_data, apr_size_t size)
{
	baidu_synth_channel_t *synth_channel = (baidu_synth_channel_t *)user_data;
	if(synth_channel && synth_channel->audio_buffer && audio_data && size > 0) {
		baidu_audio_buffer_write(synth_channel->audio_buffer, audio_data, size);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_DEBUG, 
			"Received audio data: %u bytes", (unsigned int)size);
	}
}

static void baidu_tts_on_complete_callback(void *user_data, int success, const char *error_msg)
{
	baidu_synth_channel_t *synth_channel = (baidu_synth_channel_t *)user_data;
	if(synth_channel) {
		if(success) {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
				"Baidu TTS synthesis completed successfully, audio buffer ready for playback");
			synth_channel->audio_write_complete = TRUE;
		} else {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Baidu TTS synthesis failed: %s", error_msg ? error_msg : "unknown error");
			baidu_synth_channel_speak_complete(synth_channel, SYNTHESIZER_COMPLETION_CAUSE_ERROR);
		}
	}
}

static void baidu_tts_on_error_callback(void *user_data, const char *error_msg)
{
	baidu_synth_channel_t *synth_channel = (baidu_synth_channel_t *)user_data;
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
		"Baidu TTS error: %s", error_msg ? error_msg : "unknown error");
	if(synth_channel) {
		baidu_synth_channel_speak_complete(synth_channel, SYNTHESIZER_COMPLETION_CAUSE_ERROR);
	}
}

static char* baidu_extract_text_from_ssml(apr_pool_t *pool, const char *ssml, apr_size_t len)
{
	char *text = apr_palloc(pool, len + 1);
	char *dst = text;
	const char *src = ssml;
	const char *end = ssml + len;
	apt_bool_t in_tag = FALSE;
	
	memset(text, 0, len + 1);
	
	while(src < end) {
		if(*src == '<') {
			in_tag = TRUE;
			src++;
			continue;
		}
		if(*src == '>') {
			in_tag = FALSE;
			src++;
			continue;
		}
		if(!in_tag) {
			*dst++ = *src;
		}
		src++;
	}
	
	return text;
}

void baidu_synth_channel_speak_complete(baidu_synth_channel_t *synth_channel, 
	mrcp_synth_completion_cause_e cause)
{
	if(!synth_channel->speak_request) {
		return;
	}
	
	mrcp_message_t *message = mrcp_event_create(
		synth_channel->speak_request,
		SYNTHESIZER_SPEAK_COMPLETE,
		synth_channel->speak_request->pool);
	
	if(message) {
		mrcp_synth_header_t *synth_header = mrcp_resource_header_prepare(message);
		if(synth_header) {
			synth_header->completion_cause = cause;
			mrcp_resource_header_property_add(message, SYNTHESIZER_HEADER_COMPLETION_CAUSE);
		}
		message->start_line.request_state = MRCP_REQUEST_STATE_COMPLETE;
		
		synth_channel->speak_request = NULL;
		synth_channel->state = BAIDU_SYNTH_STATE_IDLE;
		
		if(synth_channel->audio_buffer) {
			baidu_audio_buffer_reset(synth_channel->audio_buffer);
		}
		
		mrcp_engine_channel_message_send(synth_channel->channel, message);
	}
}

static apt_bool_t baidu_synth_channel_speak(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	const mpf_codec_descriptor_t *descriptor = mrcp_engine_source_stream_codec_get(channel);
	
	if(!descriptor) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Failed to Get Codec Descriptor " APT_SIDRES_FMT, 
			MRCP_MESSAGE_SIDRES(request));
		response->start_line.status_code = MRCP_STATUS_CODE_METHOD_FAILED;
		return FALSE;
	}
	
	synth_channel->sample_rate = descriptor->sampling_rate;
	synth_channel->state = BAIDU_SYNTH_STATE_SYNTHESIZING;
	synth_channel->paused = FALSE;
	synth_channel->retry_count = 0;
	
	if(!synth_channel->audio_buffer) {
		synth_channel->audio_buffer = baidu_audio_buffer_create(65536, channel->pool);
	}
	
	const char *content_type = NULL;
	mrcp_generic_header_t *generic_header = mrcp_generic_header_get(request);
	if(generic_header && mrcp_generic_header_property_check(request, GENERIC_HEADER_CONTENT_TYPE) == TRUE) {
		content_type = generic_header->content_type.buf;
	}
	
	char *speak_text = NULL;
	if(content_type && strstr(content_type, "ssml")) {
		speak_text = baidu_extract_text_from_ssml(request->pool, 
			request->body.buf, request->body.length);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
			"SPEAK (SSML -> text): [%s]", speak_text);
	} else {
		speak_text = apr_pstrndup(request->pool, request->body.buf, request->body.length);
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
			"SPEAK (plain text): [%s]", speak_text);
	}
	
	if(!synth_channel->ws_client) {
		synth_channel->ws_client = baidu_tts_client_create(
			&synth_channel->baidu_engine->config, channel->pool);
		if(!synth_channel->ws_client) {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Failed to create Baidu TTS client");
			response->start_line.status_code = MRCP_STATUS_CODE_METHOD_FAILED;
			return FALSE;
		}
		baidu_tts_client_t *tts_client = (baidu_tts_client_t *)synth_channel->ws_client;
		tts_client->callbacks.on_audio = baidu_tts_on_audio_callback;
		tts_client->callbacks.on_complete = baidu_tts_on_complete_callback;
		tts_client->callbacks.on_error = baidu_tts_on_error_callback;
		tts_client->callbacks.user_data = synth_channel;
	}
	
	baidu_tts_client_t *tts_client = (baidu_tts_client_t *)synth_channel->ws_client;
	apr_size_t voice_id = 0;
	if(synth_channel->voice_name.length > 0) {
		voice_id = (apr_size_t)atoi(synth_channel->voice_name.buf);
	}
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Starting Baidu TTS synthesis: rate=%u, voice=%u, volume=%u",
		(unsigned int)synth_channel->sample_rate, 
		(unsigned int)voice_id,
		(unsigned int)synth_channel->prosody_volume);
	
	if(!baidu_tts_client_synthesize(tts_client, speak_text, 
		synth_channel->sample_rate, voice_id,
		synth_channel->prosody_rate, synth_channel->prosody_volume)) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Failed to start Baidu TTS synthesis");
		response->start_line.status_code = MRCP_STATUS_CODE_METHOD_FAILED;
		return FALSE;
	}
	
	response->start_line.request_state = MRCP_REQUEST_STATE_INPROGRESS;
	mrcp_engine_channel_message_send(channel, response);
	
	synth_channel->speak_request = request;
	
	return TRUE;
}

static apt_bool_t baidu_synth_channel_stop(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	synth_channel->stop_response = response;
	synth_channel->state = BAIDU_SYNTH_STATE_STOPPING;
	return TRUE;
}

static apt_bool_t baidu_synth_channel_pause(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	synth_channel->paused = TRUE;
	synth_channel->state = BAIDU_SYNTH_STATE_PAUSED;
	mrcp_engine_channel_message_send(channel, response);
	return TRUE;
}

static apt_bool_t baidu_synth_channel_resume(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	synth_channel->paused = FALSE;
	synth_channel->state = BAIDU_SYNTH_STATE_SYNTHESIZING;
	mrcp_engine_channel_message_send(channel, response);
	return TRUE;
}

static apt_bool_t baidu_synth_channel_set_params(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	mrcp_synth_header_t *req_synth_header = mrcp_resource_header_get(request);
	
	if(req_synth_header) {
		if(mrcp_resource_header_property_check(request, SYNTHESIZER_HEADER_VOICE_NAME) == TRUE) {
			synth_channel->voice_name = req_synth_header->voice_param.name;
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
				"Set Voice Name [%s]", synth_channel->voice_name.buf);
		}
		if(mrcp_resource_header_property_check(request, SYNTHESIZER_HEADER_PROSODY_RATE) == TRUE) {
			if(req_synth_header->prosody_param.rate.type == PROSODY_RATE_TYPE_LABEL) {
				switch(req_synth_header->prosody_param.rate.value.label) {
					case PROSODY_RATE_XSLOW: synth_channel->prosody_rate = 1; break;
					case PROSODY_RATE_SLOW: synth_channel->prosody_rate = 3; break;
					case PROSODY_RATE_MEDIUM: synth_channel->prosody_rate = 5; break;
					case PROSODY_RATE_FAST: synth_channel->prosody_rate = 7; break;
					case PROSODY_RATE_XFAST: synth_channel->prosody_rate = 9; break;
					default: synth_channel->prosody_rate = 5; break;
				}
			}
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
				"Set Prosody Rate [%d]", (int)synth_channel->prosody_rate);
		}
		if(mrcp_resource_header_property_check(request, SYNTHESIZER_HEADER_PROSODY_VOLUME) == TRUE) {
			if(req_synth_header->prosody_param.volume.type == PROSODY_VOLUME_TYPE_LABEL) {
				switch(req_synth_header->prosody_param.volume.value.label) {
					case PROSODY_VOLUME_SILENT: synth_channel->prosody_volume = 0; break;
					case PROSODY_VOLUME_XSOFT: synth_channel->prosody_volume = 2; break;
					case PROSODY_VOLUME_SOFT: synth_channel->prosody_volume = 4; break;
					case PROSODY_VOLUME_MEDIUM: synth_channel->prosody_volume = 5; break;
					case PROSODY_VOLUME_LOUD: synth_channel->prosody_volume = 7; break;
					case PROSODY_VOLUME_XLOUD: synth_channel->prosody_volume = 9; break;
					default: synth_channel->prosody_volume = 5; break;
				}
			}
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
				"Set Prosody Volume [%d]", (int)synth_channel->prosody_volume);
		}
	}
	
	mrcp_engine_channel_message_send(channel, response);
	return TRUE;
}

static apt_bool_t baidu_synth_channel_get_params(mrcp_engine_channel_t *channel, 
	mrcp_message_t *request, mrcp_message_t *response)
{
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	mrcp_synth_header_t *req_synth_header = mrcp_resource_header_get(request);
	
	if(req_synth_header) {
		mrcp_synth_header_t *res_synth_header = mrcp_resource_header_prepare(response);
		
		if(mrcp_resource_header_property_check(request, SYNTHESIZER_HEADER_VOICE_NAME) == TRUE) {
			if(synth_channel->voice_name.length > 0) {
				res_synth_header->voice_param.name = synth_channel->voice_name;
			} else {
				apt_string_set(&res_synth_header->voice_param.name, "default");
			}
			mrcp_resource_header_property_add(response, SYNTHESIZER_HEADER_VOICE_NAME);
		}
	}
	
	mrcp_engine_channel_message_send(channel, response);
	return TRUE;
}

apt_bool_t baidu_synth_channel_request_dispatch(mrcp_engine_channel_t *channel, mrcp_message_t *request)
{
	apt_bool_t processed = FALSE;
	mrcp_message_t *response = mrcp_response_create(request, request->pool);
	
	switch(request->start_line.method_id) {
		case SYNTHESIZER_SET_PARAMS:
			processed = baidu_synth_channel_set_params(channel, request, response);
			break;
		case SYNTHESIZER_GET_PARAMS:
			processed = baidu_synth_channel_get_params(channel, request, response);
			break;
		case SYNTHESIZER_SPEAK:
			processed = baidu_synth_channel_speak(channel, request, response);
			break;
		case SYNTHESIZER_STOP:
			processed = baidu_synth_channel_stop(channel, request, response);
			break;
		case SYNTHESIZER_PAUSE:
			processed = baidu_synth_channel_pause(channel, request, response);
			break;
		case SYNTHESIZER_RESUME:
			processed = baidu_synth_channel_resume(channel, request, response);
			break;
		case SYNTHESIZER_BARGE_IN_OCCURRED:
			processed = baidu_synth_channel_stop(channel, request, response);
			break;
		default:
			break;
	}
	
	if(processed == FALSE) {
		mrcp_engine_channel_message_send(channel, response);
	}
	return TRUE;
}

apt_bool_t baidu_synth_msg_signal(baidu_synth_msg_type_e type, mrcp_engine_channel_t *channel, mrcp_message_t *request)
{
	apt_bool_t status = FALSE;
	baidu_synth_channel_t *synth_channel = channel->method_obj;
	baidu_synth_engine_t *baidu_engine = synth_channel->baidu_engine;
	apt_task_t *task = apt_consumer_task_base_get(baidu_engine->task);
	apt_task_msg_t *msg = apt_task_msg_get(task);
	
	if(msg) {
		baidu_synth_msg_t *baidu_msg;
		msg->type = TASK_MSG_USER;
		baidu_msg = (baidu_synth_msg_t*) msg->data;
		
		baidu_msg->type = type;
		baidu_msg->channel = channel;
		baidu_msg->request = request;
		status = apt_task_msg_signal(task, msg);
	}
	return status;
}

apt_bool_t baidu_synth_msg_process(apt_task_t *task, apt_task_msg_t *msg)
{
	baidu_synth_msg_t *baidu_msg = (baidu_synth_msg_t*)msg->data;
	
	switch(baidu_msg->type) {
		case BAIDU_SYNTH_MSG_OPEN_CHANNEL:
			mrcp_engine_channel_open_respond(baidu_msg->channel, TRUE);
			break;
		case BAIDU_SYNTH_MSG_CLOSE_CHANNEL:
			{
				baidu_synth_channel_t *synth_channel = baidu_msg->channel->method_obj;
				if(synth_channel->audio_buffer) {
					baidu_audio_buffer_destroy(synth_channel->audio_buffer);
					synth_channel->audio_buffer = NULL;
				}
				mrcp_engine_channel_close_respond(baidu_msg->channel);
			}
			break;
		case BAIDU_SYNTH_MSG_REQUEST_PROCESS:
			baidu_synth_channel_request_dispatch(baidu_msg->channel, baidu_msg->request);
			break;
		default:
			break;
	}
	return TRUE;
}
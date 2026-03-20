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

#include "baidu_tts_client.h"
#include <curl/curl.h>
#include <jansson.h>
#include <string.h>

#define BAIDU_TTS_TOKEN_URL "https://aip.baidubce.com/oauth/2.0/token"
#define BAIDU_TTS_API_URL "https://tsn.baidu.com/text2audio"

extern apt_log_source_t *BAIDU_SYNTH_PLUGIN;

#define BAIDU_SYNTH_LOG_MARK   APT_LOG_MARK_DECLARE(BAIDU_SYNTH_PLUGIN)

typedef struct {
	char *data;
	size_t size;
	apr_pool_t *pool;
} http_response_t;

static size_t http_write_callback(void *contents, size_t size, size_t nmemb, void *userp)
{
	size_t total_size = size * nmemb;
	http_response_t *resp = (http_response_t *)userp;
	
	char *new_data = apr_palloc(resp->pool, resp->size + total_size + 1);
	if(resp->data) {
		memcpy(new_data, resp->data, resp->size);
	}
	memcpy(new_data + resp->size, contents, total_size);
	new_data[resp->size + total_size] = '\0';
	
	resp->data = new_data;
	resp->size += total_size;
	
	return total_size;
}

static char* baidu_get_access_token(baidu_synth_config_t *config, apr_pool_t *pool)
{
	if(!config || config->api_key.length == 0 || config->secret_key.length == 0) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: API key or secret key not configured");
		return NULL;
	}
	
	CURL *curl = curl_easy_init();
	if(!curl) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Failed to initialize curl");
		return NULL;
	}
	
	char url[1024];
	snprintf(url, sizeof(url), 
		"%s?grant_type=client_credentials&client_id=%s&client_secret=%s",
		BAIDU_TTS_TOKEN_URL,
		config->api_key.buf,
		config->secret_key.buf);
	
	http_response_t resp = { NULL, 0, pool };
	
	struct curl_slist *headers = NULL;
	headers = curl_slist_append(headers, "Content-Type: application/json");
	
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, http_write_callback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
	
	CURLcode res = curl_easy_perform(curl);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	
	if(res != CURLE_OK || !resp.data) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Failed to get access token: %s", curl_easy_strerror(res));
		return NULL;
	}
	
	json_t *root = NULL;
	json_error_t error;
	root = json_loads(resp.data, 0, &error);
	if(!root) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Failed to parse token response: %s", error.text);
		return NULL;
	}
	
	json_t *token_json = json_object_get(root, "access_token");
	if(!token_json || !json_is_string(token_json)) {
		json_t *error_desc = json_object_get(root, "error_description");
		if(error_desc && json_is_string(error_desc)) {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Baidu TTS: Token error: %s", json_string_value(error_desc));
		} else {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Baidu TTS: No access_token in response");
		}
		json_decref(root);
		return NULL;
	}
	
	const char *token = json_string_value(token_json);
	char *token_copy = apr_pstrdup(pool, token);
	
	json_decref(root);
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: Got access token successfully");
	
	return token_copy;
}

baidu_tts_client_t* baidu_tts_client_create(baidu_synth_config_t *config, apr_pool_t *pool)
{
	baidu_tts_client_t *client = apr_palloc(pool, sizeof(baidu_tts_client_t));
	if(!client) {
		return NULL;
	}
	
	memset(client, 0, sizeof(baidu_tts_client_t));
	client->config = config;
	client->pool = pool;
	client->state = BAIDU_TTS_STATE_DISCONNECTED;
	client->max_retries = config->retry_max_attempts;
	
	if(apr_thread_mutex_create(&client->mutex, APR_THREAD_MUTEX_DEFAULT, pool) != APR_SUCCESS) {
		return NULL;
	}
	
	return client;
}

void baidu_tts_client_destroy(baidu_tts_client_t *client)
{
	if(client) {
		if(client->mutex) {
			apr_thread_mutex_destroy(client->mutex);
			client->mutex = NULL;
		}
	}
}

apt_bool_t baidu_tts_client_synthesize(baidu_tts_client_t *client,
	const char *text,
	apr_size_t sample_rate,
	apr_size_t voice,
	apr_size_t rate,
	apr_size_t volume)
{
	if(!client || !text) {
		return FALSE;
	}
	
	apr_thread_mutex_lock(client->mutex);
	
	if(!client->access_token || client->token_expire_time == 0) {
		client->access_token = baidu_get_access_token(client->config, client->pool);
		if(!client->access_token) {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Failed to get Baidu access token");
			apr_thread_mutex_unlock(client->mutex);
			return FALSE;
		}
		client->token_expire_time = 1;
	}
	
	client->request_text = apr_pstrdup(client->pool, text);
	client->sample_rate = sample_rate;
	client->voice = voice;
	client->rate = rate;
	client->volume = volume;
	
	CURL *curl = curl_easy_init();
	if(!curl) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Failed to initialize curl for synthesis");
		apr_thread_mutex_unlock(client->mutex);
		return FALSE;
	}
	
	char *encoded_text = curl_easy_escape(curl, text, 0);
	if(!encoded_text) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Failed to encode text");
		curl_easy_cleanup(curl);
		apr_thread_mutex_unlock(client->mutex);
		return FALSE;
	}
	
	int aue;
	if(sample_rate == 16000) {
		aue = 4;
	} else {
		aue = 5;
	}
	
	char post_fields[8192];
	snprintf(post_fields, sizeof(post_fields),
		"tok=%s"
		"&tex=%s"
		"&cuid=unimrcp_server"
		"&ctp=1"
		"&lan=zh"
		"&spd=%u"
		"&pit=5"
		"&vol=%u"
		"&per=%u"
		"&aue=%d",
		client->access_token,
		encoded_text,
		(unsigned int)rate,
		(unsigned int)volume,
		(unsigned int)voice,
		aue);
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: API URL: %s", BAIDU_TTS_API_URL);
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: Sample rate: %u, aue: %d (4=16k pcm, 5=8k pcm)", 
		(unsigned int)sample_rate, aue);
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: Request params: tok=%s, tex=%s, cuid=unimrcp_server, ctp=1, lan=zh, spd=%u, pit=5, vol=%u, per=%u, aue=%d",
		client->access_token,
		encoded_text,
		(unsigned int)rate,
		(unsigned int)volume,
		(unsigned int)voice,
		aue);
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: Original text: %s", text);
	
	curl_free(encoded_text);
	
	http_response_t resp = { NULL, 0, client->pool };
	
	struct curl_slist *headers = NULL;
	headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
	headers = curl_slist_append(headers, "Accept: */*");
	
	curl_easy_setopt(curl, CURLOPT_URL, BAIDU_TTS_API_URL);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_fields);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, http_write_callback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
	
	CURLcode res = curl_easy_perform(curl);
	
	long http_code = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
	
	char *content_type = NULL;
	curl_easy_getinfo(curl, CURLINFO_CONTENT_TYPE, &content_type);
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: HTTP response code: %ld, content-type: %s, data size: %u bytes", 
		http_code, content_type ? content_type : "unknown", (unsigned int)resp.size);
	
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	
	if(res != CURLE_OK) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: HTTP request failed: %s", curl_easy_strerror(res));
		apr_thread_mutex_unlock(client->mutex);
		return FALSE;
	}
	
	if(!resp.data || resp.size == 0) {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Empty response from server");
		apr_thread_mutex_unlock(client->mutex);
		return FALSE;
	}
	
	if(resp.size > 0 && resp.data[0] == '{') {
		apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
			"Baidu TTS: Response body (JSON): %s", resp.data);
		json_t *root = NULL;
		json_error_t error;
		root = json_loads(resp.data, 0, &error);
		if(root) {
			json_t *err_msg = json_object_get(root, "err_msg");
			json_t *err_no = json_object_get(root, "err_no");
			json_t *err_detail = json_object_get(root, "err_detail");
			json_t *error_msg = json_object_get(root, "error");
			json_t *error_desc = json_object_get(root, "error_description");
			
			if(err_msg && json_is_string(err_msg)) {
				apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
					"Baidu TTS: API error: %s (err_no: %d)", 
					json_string_value(err_msg),
					err_no && json_is_integer(err_no) ? (int)json_integer_value(err_no) : -1);
			}
			if(err_detail && json_is_string(err_detail)) {
				apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
					"Baidu TTS: Error detail: %s", json_string_value(err_detail));
			}
			if(error_msg && json_is_string(error_msg)) {
				apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
					"Baidu TTS: OAuth error: %s", json_string_value(error_msg));
			}
			if(error_desc && json_is_string(error_desc)) {
				apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
					"Baidu TTS: OAuth error description: %s", json_string_value(error_desc));
			}
			json_decref(root);
		} else {
			apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_WARNING, 
				"Baidu TTS: Failed to parse JSON: %s", error.text);
		}
		apr_thread_mutex_unlock(client->mutex);
		return FALSE;
	}
	
	apt_log(BAIDU_SYNTH_LOG_MARK, APT_PRIO_INFO, 
		"Baidu TTS: Response body (binary/audio data), size: %u bytes, first 64 bytes (hex): %02x%02x%02x%02x%02x%02x%02x%02x...", 
		(unsigned int)resp.size,
		(unsigned char)(resp.size > 0 ? resp.data[0] : 0),
		(unsigned char)(resp.size > 1 ? resp.data[1] : 0),
		(unsigned char)(resp.size > 2 ? resp.data[2] : 0),
		(unsigned char)(resp.size > 3 ? resp.data[3] : 0),
		(unsigned char)(resp.size > 4 ? resp.data[4] : 0),
		(unsigned char)(resp.size > 5 ? resp.data[5] : 0),
		(unsigned char)(resp.size > 6 ? resp.data[6] : 0),
		(unsigned char)(resp.size > 7 ? resp.data[7] : 0));
	
	client->state = BAIDU_TTS_STATE_SYNTHESIZING;
	
	if(client->callbacks.on_audio) {
		client->callbacks.on_audio(client->callbacks.user_data, resp.data, resp.size);
	}
	
	if(client->callbacks.on_complete) {
		client->callbacks.on_complete(client->callbacks.user_data, 1, NULL);
	}
	
	client->state = BAIDU_TTS_STATE_DISCONNECTED;
	
	apr_thread_mutex_unlock(client->mutex);
	return TRUE;
}

apt_bool_t baidu_tts_client_stop(baidu_tts_client_t *client)
{
	if(!client) {
		return FALSE;
	}
	
	apr_thread_mutex_lock(client->mutex);
	client->state = BAIDU_TTS_STATE_DISCONNECTED;
	apr_thread_mutex_unlock(client->mutex);
	
	return TRUE;
}

apt_bool_t baidu_tts_client_is_connected(baidu_tts_client_t *client)
{
	if(!client) {
		return FALSE;
	}
	return client->state >= BAIDU_TTS_STATE_CONNECTED;
}

const char* baidu_tts_client_get_error(baidu_tts_client_t *client)
{
	return NULL;
}
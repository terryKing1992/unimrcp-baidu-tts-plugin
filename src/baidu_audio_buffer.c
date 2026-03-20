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
#include <string.h>

baidu_audio_buffer_t* baidu_audio_buffer_create(apr_size_t initial_capacity, apr_pool_t *pool)
{
	baidu_audio_buffer_t *buffer = apr_palloc(pool, sizeof(baidu_audio_buffer_t));
	if(!buffer) {
		return NULL;
	}
	
	buffer->data = apr_palloc(pool, initial_capacity);
	if(!buffer->data) {
		return NULL;
	}
	
	buffer->size = 0;
	buffer->capacity = initial_capacity;
	buffer->read_pos = 0;
	
	if(apr_thread_mutex_create(&buffer->mutex, APR_THREAD_MUTEX_DEFAULT, pool) != APR_SUCCESS) {
		return NULL;
	}
	
	return buffer;
}

void baidu_audio_buffer_destroy(baidu_audio_buffer_t *buffer)
{
	if(buffer) {
		if(buffer->mutex) {
			apr_thread_mutex_destroy(buffer->mutex);
			buffer->mutex = NULL;
		}
		buffer->data = NULL;
		buffer->size = 0;
		buffer->capacity = 0;
		buffer->read_pos = 0;
	}
}

apt_bool_t baidu_audio_buffer_write(baidu_audio_buffer_t *buffer, const char *data, apr_size_t size)
{
	if(!buffer || !data || size == 0) {
		return FALSE;
	}
	
	apr_thread_mutex_lock(buffer->mutex);
	
	apr_size_t write_pos = buffer->size;
	apr_size_t required = write_pos + size;
	
	if(required > buffer->capacity) {
		apr_thread_mutex_unlock(buffer->mutex);
		return FALSE;
	}
	
	memcpy(buffer->data + write_pos, data, size);
	buffer->size = required;
	
	apr_thread_mutex_unlock(buffer->mutex);
	return TRUE;
}

apr_size_t baidu_audio_buffer_read(baidu_audio_buffer_t *buffer, char *data, apr_size_t size)
{
	if(!buffer || !data || size == 0) {
		return 0;
	}
	
	apr_thread_mutex_lock(buffer->mutex);
	
	apr_size_t available = buffer->size - buffer->read_pos;
	apr_size_t to_read = (size < available) ? size : available;
	
	if(to_read > 0) {
		memcpy(data, buffer->data + buffer->read_pos, to_read);
		buffer->read_pos += to_read;
		
		if(buffer->read_pos >= buffer->size) {
			buffer->size = 0;
			buffer->read_pos = 0;
		}
	}
	
	apr_thread_mutex_unlock(buffer->mutex);
	return to_read;
}

void baidu_audio_buffer_reset(baidu_audio_buffer_t *buffer)
{
	if(!buffer) {
		return;
	}
	
	apr_thread_mutex_lock(buffer->mutex);
	buffer->size = 0;
	buffer->read_pos = 0;
	apr_thread_mutex_unlock(buffer->mutex);
}

apr_size_t baidu_audio_buffer_available(baidu_audio_buffer_t *buffer)
{
	if(!buffer) {
		return 0;
	}
	
	apr_thread_mutex_lock(buffer->mutex);
	apr_size_t available = buffer->size - buffer->read_pos;
	apr_thread_mutex_unlock(buffer->mutex);
	
	return available;
}
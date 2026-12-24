/* Uses the existing output endpoint and lifecycle. Stereo DSP/master stays on
   1/2; spare native channels are written by the same callback and clock. */

static unsigned ts_audio_output_channels_for(const char *device)
{
    SDL_AudioSpec spec;
#if SDL_VERSION_ATLEAST(2, 24, 0)
    if (!device) {
        SDL_zero(spec);
        if (SDL_GetDefaultAudioInfo(NULL, &spec, 0) == 0) return spec.channels;
    }
#endif
#if SDL_VERSION_ATLEAST(2, 0, 16)
    int count = SDL_GetNumAudioDevices(0);
    for (int i = 0; i < count; ++i) {
        const char *name = SDL_GetAudioDeviceName(i, 0);
        if (device && (!name || strcmp(name, device))) continue;
        SDL_zero(spec);
        if (SDL_GetAudioDeviceSpec(i, 0, &spec) == 0) return spec.channels;
        if (!device) break;
    }
#else
    (void)device; (void)spec;
#endif
    return 0;
}

static unsigned ts_audio_insert_offered_channels(void)
{
    if (ts_real_output && ts_output_endpoint.channels)
        return ts_output_endpoint.channels > TS_INSERT_MAX_CHANNELS ?
               TS_INSERT_MAX_CHANNELS : ts_output_endpoint.channels;
    unsigned n=ts_audio_output_channels_for(ts_configured_output_name());
    return n>TS_INSERT_MAX_CHANNELS?TS_INSERT_MAX_CHANNELS:n;
}

#if defined(TAPESISTER_HAS_ASIO)
static SDL_AudioSpec ts_asio_master_callback;
static void ts_asio_render_master(void *userdata, Uint8 *stream, int bytes)
{
    AudioState *audio=userdata;
    unsigned frames=0, channels=0;
    const float *input=ts_asio_input_block(&frames,&channels);
    ts_insert_duplex_block(&audio->sister.insert,1,input,frames,channels);
    unsigned outputs=audio->output_device_channels?audio->output_device_channels:2;
    int enabled=atomic_load(&duet.enabled) && !audio->sister.matrix.tessa_send;
    int patch=enabled && audio->sister.matrix.tessa_patched;
    int stopped=audio->engine_stopped || !ts_audio_range_contains(audio->output_range,0,outputs) ||
        !ts_audio_range_contains(audio->output_range,1,outputs) || frames>(unsigned)bytes/(sizeof(float)*outputs);
    if(patch)du_render(input,channels,NULL,outputs,frames,(unsigned)audio->output_rate,stopped,&du_return);
    ts_asio_master_callback.callback(ts_asio_master_callback.userdata,stream,bytes);
    if(patch)du_return_finish(&du_return,(float *)stream,outputs);
    else if(enabled)du_audio(input,channels,(float *)stream,outputs,frames,(unsigned)audio->output_rate,
                             stopped||audio->engine_stopped);
    ts_insert_duplex_block(&audio->sister.insert,1,NULL,0,0);
}
#endif

static SDL_AudioDeviceID ts_audio_open_output_native(const char *device,
    const SDL_AudioSpec *desired, SDL_AudioSpec *obtained, int allowed)
{
    SDL_AudioSpec request = *desired;
    if (ts_live_config) {
        ts_native_ranges[0]=ts_live_config->audio_output_range;
        ts_native_ranges[1]=ts_live_config->audio_input_range;
    }
    if (!ts_audio_range_valid(ts_native_ranges[0]) || !ts_audio_range_valid(ts_native_ranges[1])) {
        SDL_SetError("Invalid audio channel range"); return 0;
    }
#if defined(TAPESISTER_HAS_ASIO)
    if (ts_asio_selected) {
        if (!ts_asio_set_ranges(ts_native_ranges[0],ts_native_ranges[1])) {
            SDL_SetError("Close the ASIO stream before changing channel ranges"); return 0;
        }
        ts_asio_master_callback=*desired;
        request.callback=ts_asio_render_master;
    }
#endif
    {
        unsigned channels = ts_audio_output_channels_for(device);
        if (!ts_jack_selected && channels && !ts_audio_range_fits(ts_native_ranges[0],channels)) {
            SDL_SetError("Output range exceeds this device's %u channels",channels); return 0;
        }
        if (channels >= 2 && channels <= 255) {
            request.channels = (Uint8)channels;
            /* Without this flag SDL may silently downmix SEND into Master. */
            allowed |= SDL_AUDIO_ALLOW_CHANNELS_CHANGE;
        }
    }
    allowed |= SDL_AUDIO_ALLOW_CHANNELS_CHANGE;
    SDL_AudioDeviceID result = SDL_OpenAudioDevice(device, 0, &request, obtained, allowed);
    if (result && (obtained->channels < 1 || obtained->freq <= 0 || obtained->samples == 0 ||
                   obtained->format != AUDIO_F32SYS)) {
        SDL_CloseAudioDevice(result);
        SDL_SetError("Output must expose float audio at a valid rate and buffer size");
        return 0;
    }
    if (result && !ts_audio_range_fits(ts_native_ranges[0],obtained->channels)) {
        SDL_CloseAudioDevice(result);
        SDL_SetError("Output range exceeds the opened device's %u channels",obtained->channels); return 0;
    }
    return result;
}

static void ts_audio_commit_output_layout(AudioState *audio, const SDL_AudioSpec *spec)
{
    ts_active_ranges[0]=ts_native_ranges[0];
    ts_active_ranges[1]=ts_native_ranges[1];
    if (!audio) return;
    audio->output_range=ts_active_ranges[0];
    audio->input_range=ts_active_ranges[1];
    ++audio->audio_health_generation;
    ts_session_log_discontinuity("output device configuration changed");
    if (audio->realtime_diagnostics_enabled)
        ts_realtime_diagnostics_discontinuity(&audio->realtime_diagnostics);
    ts_insert_duplex_block(&audio->sister.insert,ts_asio_selected,NULL,0,0);
    (void)ts_spatial_prepare(&audio->sister.spatial,(unsigned)spec->freq);
    audio->output_device_channels = spec->channels;
    audio->speaker_test_remaining=0;audio->speaker_test_gain=0;
    audio->sister.insert.output_channels = spec->channels;
    ts_input_monitor_discard(&audio->sister.insert.return_monitor);
}

#include "main_sdl_insert_devices.inc"

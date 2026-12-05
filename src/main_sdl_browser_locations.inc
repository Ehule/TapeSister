/* One host browser owns this dialog. Keep its working list out of every
   TsBrowser instance, and leave the underlying file selection intact. */
static TsBrowserLocations browser_places;

static void locations_close(TsBrowser *browser)
{
    browser->locations = NULL;
    if (!ts_browser_edits_text(browser)) SDL_StopTextInput();
}

static void locations_open_folder(TsBrowser *browser)
{
    TsBrowserLocations *places = browser->locations;
    const char *path = places->selected >= 0 ? places->paths[places->selected] : places->address;
    if (ts_browser_go_to_directory(browser, path)) locations_close(browser);
    else snprintf(places->message, sizeof(places->message), "%s", browser->message);
}

static void locations_select(TsBrowserLocations *places, int index)
{
    places->selected = SDL_clamp(index, -1, places->count - 1);
    places->select_all = 0;
    if (places->selected < 0) return;
    if (places->selected < places->first) places->first = places->selected;
    if (places->selected >= places->first + TS_BROWSER_VISIBLE_ROWS)
        places->first = places->selected - TS_BROWSER_VISIBLE_ROWS + 1;
}

static void locations_insert(TsBrowserLocations *places, const char *value)
{
    if (!value || !*value) return;
    size_t length = strlen(value);
    /* Explorer's Copy as path wraps the folder in quotes. */
    if (length >= 2 && value[0] == '"' && value[length - 1] == '"') {
        ++value;
        length -= 2;
    }
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)value[i] < 32) return;
    size_t used = places->select_all ? 0 : strlen(places->address);
    if (length >= sizeof(places->address) - used) {
        snprintf(places->message, sizeof(places->message), "FOLDER PATH IS TOO LONG");
        return;
    }
    if (places->select_all) {
        places->address[0] = 0;
        places->cursor = 0;
    }
    locations_select(places, -1);
    memmove(places->address + places->cursor + length, places->address + places->cursor,
            used - places->cursor + 1);
    memcpy(places->address + places->cursor, value, length);
    places->cursor += length;
    places->message[0] = 0;
}

static void locations_edit_key(TsBrowserLocations *places, SDL_Keycode key)
{
    places->selected = -1;
    size_t length = strlen(places->address), cursor = places->cursor;
    size_t start = cursor, end = cursor;
    if (start) {
        --start;
        while (start && ((unsigned char)places->address[start] & 0xc0) == 0x80) --start;
    }
    if (end < length) {
        ++end;
        while (((unsigned char)places->address[end] & 0xc0) == 0x80) ++end;
    }
    if (key == SDLK_HOME) places->cursor = 0;
    else if (key == SDLK_END) places->cursor = length;
    else if (key == SDLK_LEFT) places->cursor = places->select_all ? 0 : start;
    else if (key == SDLK_RIGHT) places->cursor = places->select_all ? length : end;
    else {
        if (places->select_all) { start = 0; end = length; }
        else if (key == SDLK_BACKSPACE) end = cursor;
        else start = cursor;
        memmove(places->address + start, places->address + end, length - end + 1);
        places->cursor = start;
    }
    places->select_all = 0;
}

static int browser_locations_event(const SDL_Event *event, SDL_Window *window,
    SDL_AudioDeviceID device, AudioState *audio, TsUiState *ui, BrowserAudition *audition)
{
    TsBrowser *browser = &ui->browser;
    if (browser->mode == TS_BROWSER_CLOSED || event_window_id(event) != SDL_GetWindowID(window) ||
        browser->creating_directory || ui->file_busy || ui->exit_confirm_open ||
        ui->project_overwrite_confirm_open || ui->import_preview_open) return 0;
    int click = event->type == SDL_MOUSEBUTTONDOWN && event->button.button == SDL_BUTTON_LEFT;
    int x = 0, y = 0;
    if (click) logical_mouse(window, event->button.x, event->button.y, &x, &y);
    int keydown = event->type == SDL_KEYDOWN;
    SDL_Keycode key = keydown ? event->key.keysym.sym : SDLK_UNKNOWN;
    int ctrl = keydown && (event->key.keysym.mod & KMOD_CTRL);
    TsBrowserLocations *places = browser->locations;
    if (!places) {
        if (!(ctrl && key == SDLK_l) &&
            !(click && x >= TS_BROWSER_LOCATIONS_X && x < TS_BROWSER_LOCATIONS_X + TS_BROWSER_LOCATIONS_W &&
              y >= TS_BROWSER_LOCATIONS_Y && y < TS_BROWSER_LOCATIONS_Y + 23)) return 0;
        browser_audition_stop(device, audio, ui, audition, 1);
        browser->overwrite_armed = browser->dragging_scrollbar = 0;
        ts_browser_list_locations(&browser_places);
        browser->locations = &browser_places;
        SDL_StartTextInput();
        return 1;
    }
    if (event->type == SDL_TEXTINPUT) locations_insert(places, event->text.text);
    else if (keydown) {
        if (key == SDLK_ESCAPE) locations_close(browser);
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (!event->key.repeat) locations_open_folder(browser);
        } else if (ctrl && (key == SDLK_a || key == SDLK_l)) {
            places->selected = -1;
            places->select_all = 1;
        } else if (ctrl && key == SDLK_v) {
            char *clipboard = SDL_GetClipboardText();
            locations_insert(places, clipboard);
            SDL_free(clipboard);
        } else if (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN) {
            int step = key == SDLK_UP || key == SDLK_DOWN ? 1 : TS_BROWSER_VISIBLE_ROWS;
            locations_select(places, places->selected + (key == SDLK_UP || key == SDLK_PAGEUP ? -step : step));
        } else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME || key == SDLK_END ||
                   key == SDLK_BACKSPACE || key == SDLK_DELETE) locations_edit_key(places, key);
    } else if (click) {
        if (x >= TS_BROWSER_LIST_X && x < 576 && y >= TS_BROWSER_LIST_Y &&
            y < TS_BROWSER_LIST_Y + TS_BROWSER_SCROLL_H) {
            int at = places->first + (y - TS_BROWSER_LIST_Y) / TS_BROWSER_ROW_H;
            if (at < places->count) {
                locations_select(places, at);
                if (event->button.clicks >= 2) locations_open_folder(browser);
            }
        } else if (x >= 58 && x < 576 && y >= 294 && y < 318) {
            locations_select(places, -1);
            places->cursor = strlen(places->address);
        } else if (y >= 326 && y < 349) {
            if (x >= 58 && x < 178) locations_open_folder(browser);
            if (x >= 188 && x < 272) locations_close(browser);
        }
    } else if (event->type == SDL_MOUSEWHEEL) {
        int delta = event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.y : event->wheel.y;
        places->first = SDL_clamp(places->first - delta * 3, 0, SDL_max(0, places->count - TS_BROWSER_VISIBLE_ROWS));
    } else return 0;
    return 1;
}

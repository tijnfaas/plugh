// SPDX-License-Identifier: GPL-3.0-or-later
//
// The web server behind the transfer page. See transfer_server.h.
//
// ESP-IDF's HTTP server calls a handler in its own task for every request.
// The handlers are thin: they check the code, read the names from the
// address, and leave the work to stories.h. The page itself is one file,
// transfer_page.html, that the build puts in the firmware.
//
// Three things guard the stories:
//
//   - Every request that reads or changes something must carry the code that
//     is on the screen of the M9, in a header. The page asks the user for it.
//   - Names never become paths here. stories.h refuses a name that is not a
//     plain story file name.
//   - An upload is received into a file of its own and only becomes a story
//     when it has arrived whole.
//
// The connection is plain http. Someone who can listen in on the network can
// read the code; the page is meant for a network the user trusts.

#include "transfer_server.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_http_server.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "stories.h"
#include "url.h"

// The largest story the page accepts. Z-machine stories are at most half a
// megabyte; stories with pictures and sound can be much larger.
#define UPLOAD_BYTES_MAXIMUM    (16 * 1024 * 1024)

// Size of the pieces in which an upload is received and written.
#define UPLOAD_PIECE_BYTES      4096

// After this many wrong codes in a row there is a new code.
#define WRONG_CODES_MAXIMUM     5

// The request header in which the page sends the code.
#define CODE_HEADER             "X-Code"

// Room for the query part of an address: two encoded file names.
#define QUERY_BYTES             512

// Stack of the server task. The handlers work with files and paths.
#define SERVER_STACK_BYTES      8192

// The page itself, built in from transfer_page.html (see CMakeLists.txt).
// It is built in as text, which ends in a zero.
extern const char PAGE[] asm("_binary_transfer_page_html_start");

static httpd_handle_t s_server;

// What transfer_server_status() reports. The server task changes it, the
// task of the screen reads it; the lock keeps the two apart.
static SemaphoreHandle_t s_status_lock;
static char s_code[TRANSFER_CODE_BYTES];
static char s_event[TRANSFER_EVENT_BYTES];
static unsigned s_status_number;
static int s_wrong_codes;

// --- Status ------------------------------------------------------------------

// Call with the lock held.
static void make_new_code(void)
{
    // Four digits, the last one first.
    unsigned number = esp_random() % 10000;
    for (int position = TRANSFER_CODE_BYTES - 2; position >= 0; position--) {
        s_code[position] = (char)('0' + number % 10);
        number /= 10;
    }
    s_code[TRANSFER_CODE_BYTES - 1] = '\0';
    s_wrong_codes = 0;
    s_status_number++;
}

// Remembers what the page did last, for the screen of the M9: `what` and
// the story it was done to.
static void report_event(const char *what, const char *file_name)
{
    xSemaphoreTake(s_status_lock, portMAX_DELAY);
    snprintf(s_event, sizeof(s_event), "%s %s", what, file_name);
    s_status_number++;
    xSemaphoreGive(s_status_lock);
}

unsigned transfer_server_status(char *code, char *event)
{
    if (s_status_lock == NULL) {
        code[0] = '\0';
        event[0] = '\0';
        return 0;
    }
    xSemaphoreTake(s_status_lock, portMAX_DELAY);
    strcpy(code, s_code);
    strcpy(event, s_event);
    unsigned number = s_status_number;
    xSemaphoreGive(s_status_lock);
    return number;
}

// --- Answers -----------------------------------------------------------------

// Answers a request with a status line, such as "404 Not Found", and a
// sentence the page shows to the user.
static esp_err_t answer(httpd_req_t *request, const char *status, const char *text)
{
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "text/plain");
    return httpd_resp_sendstr(request, text);
}

// Answers for the outcome of a change to the stories.
static esp_err_t answer_result(httpd_req_t *request, stories_result_t result)
{
    switch (result) {
    case STORIES_OK:
        return answer(request, "200 OK", "Done.");
    case STORIES_BAD_NAME:
        return answer(request, "400 Bad Request",
                      "That is not a name a story can have. Use letters, digits and spaces, "
                      "and keep the ending of the file, such as .z5 or .z8.");
    case STORIES_NOT_FOUND:
        return answer(request, "404 Not Found", "There is no story of that name.");
    case STORIES_EXISTS:
        return answer(request, "409 Conflict", "There already is a story of that name.");
    default:
        return answer(request, "500 Internal Server Error", "The SD card could not be changed.");
    }
}

// --- The code ------------------------------------------------------------------

// Checks the code that came with a request. When it is wrong, answers the
// request and returns false; the handler then has nothing more to do.
static bool has_right_code(httpd_req_t *request)
{
    char code[TRANSFER_CODE_BYTES] = "";
    bool sent = httpd_req_get_hdr_value_str(request, CODE_HEADER, code, sizeof(code)) == ESP_OK;

    xSemaphoreTake(s_status_lock, portMAX_DELAY);
    bool right = sent && strcmp(code, s_code) == 0;
    if (right) {
        s_wrong_codes = 0;
    } else if (sent) {
        // Guessing must not pay: after a few wrong codes the code changes.
        s_wrong_codes++;
        if (s_wrong_codes >= WRONG_CODES_MAXIMUM) {
            make_new_code();
        }
    }
    xSemaphoreGive(s_status_lock);

    if (!right) {
        answer(request, "401 Unauthorized", "Type the code that is on the screen of the M9.");
    }
    return right;
}

// --- Reading a request -----------------------------------------------------------

// Reads the value of `key` from the address of a request. Returns false
// when it is not there or does not fit.
static bool query_value(httpd_req_t *request, const char *key, char *value, size_t value_bytes)
{
    char query[QUERY_BYTES];
    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK) {
        return false;
    }
    return url_query_value(query, key, value, value_bytes);
}

// Receives the body of a request into the file at `path`. Returns false
// when the connection or the card fails; the file is then not complete.
static bool receive_to_file(httpd_req_t *request, const char *path)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        printf("Could not create %s: %s\n", path, strerror(errno));
        return false;
    }
    char *piece = malloc(UPLOAD_PIECE_BYTES);
    if (piece == NULL) {
        fclose(file);
        return false;
    }

    bool complete = true;
    size_t remaining = request->content_len;
    while (remaining > 0 && complete) {
        size_t wanted = remaining < UPLOAD_PIECE_BYTES ? remaining : UPLOAD_PIECE_BYTES;
        int received = httpd_req_recv(request, piece, wanted);
        if (received == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (received <= 0 || fwrite(piece, 1, (size_t)received, file) != (size_t)received) {
            complete = false;
        } else {
            remaining -= (size_t)received;
        }
    }

    free(piece);
    return (fclose(file) == 0) && complete;
}

// --- Handlers ------------------------------------------------------------------

// GET / : the page itself. It needs no code; it holds nothing but the
// means to ask for one.
static esp_err_t handle_page(httpd_req_t *request)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_sendstr(request, PAGE);
}

// GET /api/stories : the list of stories.
//
// Sends the stories as JSON: [{"name":"Advent.z5","size":138240,"playing":true}].
// Names need no escaping: stories_is_valid_name() keeps out every character
// that would.
static esp_err_t handle_list(httpd_req_t *request)
{
    if (!has_right_code(request)) {
        return ESP_OK;
    }

    size_t count;
    story_t *stories = stories_list(&count);

    httpd_resp_set_type(request, "application/json");
    httpd_resp_sendstr_chunk(request, "[");
    for (size_t i = 0; i < count; i++) {
        char item[STORY_NAME_BYTES + 64];
        snprintf(item, sizeof(item), "%s{\"name\":\"%s\",\"size\":%lu,\"playing\":%s}",
                 i == 0 ? "" : ",", stories[i].file_name, stories[i].size_bytes,
                 stories[i].in_progress ? "true" : "false");
        httpd_resp_sendstr_chunk(request, item);
    }
    free(stories);
    httpd_resp_sendstr_chunk(request, "]");
    return httpd_resp_sendstr_chunk(request, NULL);
}

// POST /api/upload?name=<story>, with the file as the body of the request.
//
// An upload that is refused before its file has been read leaves that file
// waiting in the connection. Returning an error makes the server close the
// connection, instead of taking the file for the next request.
static esp_err_t handle_upload(httpd_req_t *request)
{
    if (!has_right_code(request)) {
        return ESP_FAIL;
    }

    char name[STORY_NAME_BYTES];
    if (!query_value(request, "name", name, sizeof(name)) || !stories_is_valid_name(name)) {
        answer_result(request, STORIES_BAD_NAME);
        return ESP_FAIL;
    }
    if (request->content_len == 0 || request->content_len > UPLOAD_BYTES_MAXIMUM) {
        answer(request, "413 Payload Too Large", "The file is empty or larger than 16 MB.");
        return ESP_FAIL;
    }

    char path[STORY_PATH_BYTES];
    stories_upload_path(path);
    if (!receive_to_file(request, path)) {
        stories_discard_upload();
        answer(request, "500 Internal Server Error", "The file did not arrive in one piece.");
        return ESP_FAIL;
    }

    stories_result_t result = stories_accept_upload(name);
    if (result == STORIES_OK) {
        report_event("Received", name);
    }
    return answer_result(request, result);
}

// POST /api/delete?name=<story> : deletes a story and what was saved for it.
static esp_err_t handle_delete(httpd_req_t *request)
{
    if (!has_right_code(request)) {
        return ESP_OK;
    }

    char name[STORY_NAME_BYTES];
    if (!query_value(request, "name", name, sizeof(name))) {
        return answer_result(request, STORIES_BAD_NAME);
    }

    stories_result_t result = stories_delete(name);
    if (result == STORIES_OK) {
        report_event("Deleted", name);
    }
    return answer_result(request, result);
}

// POST /api/rename?name=<story>&to=<new name> : gives a story another name.
static esp_err_t handle_rename(httpd_req_t *request)
{
    if (!has_right_code(request)) {
        return ESP_OK;
    }

    char name[STORY_NAME_BYTES];
    char new_name[STORY_NAME_BYTES];
    if (!query_value(request, "name", name, sizeof(name)) ||
        !query_value(request, "to", new_name, sizeof(new_name))) {
        return answer_result(request, STORIES_BAD_NAME);
    }

    stories_result_t result = stories_rename(name, new_name);
    if (result == STORIES_OK) {
        report_event("Renamed to", new_name);
    }
    return answer_result(request, result);
}

// --- Starting and stopping -------------------------------------------------------

static const httpd_uri_t ROUTES[] = {
    { .uri = "/",            .method = HTTP_GET,  .handler = handle_page },
    { .uri = "/api/stories", .method = HTTP_GET,  .handler = handle_list },
    { .uri = "/api/upload",  .method = HTTP_POST, .handler = handle_upload },
    { .uri = "/api/delete",  .method = HTTP_POST, .handler = handle_delete },
    { .uri = "/api/rename",  .method = HTTP_POST, .handler = handle_rename },
};

#define ROUTE_COUNT     (sizeof(ROUTES) / sizeof(ROUTES[0]))

bool transfer_server_start(void)
{
    if (s_server != NULL) {
        return true;
    }
    if (s_status_lock == NULL) {
        s_status_lock = xSemaphoreCreateMutex();
        if (s_status_lock == NULL) {
            return false;
        }
    }

    xSemaphoreTake(s_status_lock, portMAX_DELAY);
    s_event[0] = '\0';
    make_new_code();
    xSemaphoreGive(s_status_lock);

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = SERVER_STACK_BYTES;
    config.max_uri_handlers = ROUTE_COUNT;
    // Make room for a new visitor by closing the connection used longest ago.
    config.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        printf("Transfer page: could not start: %s\n", esp_err_to_name(err));
        s_server = NULL;
        return false;
    }
    for (size_t i = 0; i < ROUTE_COUNT; i++) {
        if (httpd_register_uri_handler(s_server, &ROUTES[i]) != ESP_OK) {
            transfer_server_stop();
            return false;
        }
    }
    return true;
}

void transfer_server_stop(void)
{
    if (s_server == NULL) {
        return;
    }
    httpd_stop(s_server);
    s_server = NULL;
    // An upload that was under way leaves a partial file behind.
    stories_discard_upload();
}

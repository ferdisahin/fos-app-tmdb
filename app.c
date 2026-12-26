/* TMDB for FOS TV: details of films and series from The Movie Database, with the key of the viewer. */

#define FOS_APP_AGENT "FOS-TV-TMDB/" APP_VERSION
#include "fos_app.h"

#define KEY_SIZE 400

static char tmdb_key[KEY_SIZE];

/* The short key, or the long token that carries dots. */
static bool tmdb_key_valid(const char *key) {
    size_t length = strlen(key);
    for (const char *at = key; *at; ++at) if (!isalnum((unsigned char)*at) && !strchr("._-", *at)) return false;
    return strchr(key, '.') ? length > 60 && length < KEY_SIZE : length == 32;
}

static Download tmdb_fetch(const char *path, size_t limit) {
    const char *base = getenv("FOS_TEST_TMDB"); /* Tests have a server of their own. */
    char url[1400], header[KEY_SIZE + 32] = "";
    bool token = strchr(tmdb_key, '.') != NULL;
    snprintf(url, sizeof(url), "%s%s%s%s", base ? base : "https://api.themoviedb.org/3", path, token ? "" : strchr(path, '?') ? "&api_key=" : "?api_key=", token ? "" : tmdb_key);
    if (token) snprintf(header, sizeof(header), "Authorization: Bearer %s\r\n", tmdb_key);
    return request_send("GET", url, header, NULL, limit, 25);
}

/* How well a result fits. The titles in the language of the interface and in the original one count. */
static int tmdb_score(const char *title, const char *original, const char *name, int found, int year, bool series, int rank) {
    char wanted[200], words[2][200];
    int score = rank ? 0 : 20;
    web_words(name, wanted, sizeof(wanted));
    web_words(title, words[0], sizeof(words[0]));
    web_words(original, words[1], sizeof(words[1]));
    if (!wanted[0]) return 0;
    if (strcmp(words[0], wanted) == 0 || strcmp(words[1], wanted) == 0) score += 60;
    else if (web_contains(words[0], wanted) || web_contains(words[1], wanted)) score += 25;
    if (year && found) score += found == year ? 40 : abs(found - year) == 1 ? 20 : series ? 0 : -60;
    return score;
}

/* The number of the best result, 0 when nothing fits, or -1 after an error, which is then the answer. */
static int tmdb_search(const char *name, int year, bool series, const char *language, bool dated) {
    char query[600], path[900], title[200], original[200], date[16];
    web_escape(name, query, sizeof(query));
    int used = snprintf(path, sizeof(path), "/search/%s?query=%s&language=%s&include_adult=false", series ? "tv" : "movie", query, language);
    if (dated) snprintf(path + used, sizeof(path) - (size_t)used, "&%s=%d", series ? "first_air_date_year" : "year", year);
    Download download = tmdb_fetch(path, 4 << 20);
    if (download.status != 200) {
        app_fail(app_status(download.status));
        return -1;
    }
    int best = 59, id = 0, rank = 0;
    for (const char *entry = json_first(json_member(download.data, "results")); entry; entry = json_next(entry), ++rank) {
        json_text(json_member(entry, series ? "name" : "title"), title, sizeof(title));
        json_text(json_member(entry, series ? "original_name" : "original_title"), original, sizeof(original));
        json_text(json_member(entry, series ? "first_air_date" : "release_date"), date, sizeof(date));
        int score = tmdb_score(title, original, name, atoi(date), year, series, rank);
        if (score > best) {
            best = score;
            id = json_number(json_member(entry, "id"));
        }
    }
    free(download.data);
    return id;
}

/* The address of a picture in one of the sizes that TMDB offers. */
static void tmdb_picture(const char *name, const char *size, const char *value) {
    const char *images = getenv("FOS_TEST_IMAGES");
    char path[200], address[600];
    if (!json_text(value, path, sizeof(path)) || path[0] != '/') return;
    snprintf(address, sizeof(address), "%.300s/%s%.200s", images ? images : "https://image.tmdb.org/t/p", size, path);
    app_member(name, address);
}

static void tmdb_people(const char *page, bool series) {
    const char *credits = json_member(page, "credits");
    char name[120], job[40], people[120] = "";
    int count = 0;
    for (const char *entry = json_first(json_member(series ? page : credits, series ? "created_by" : "crew")); entry && count < 2; entry = json_next(entry)) {
        if (!series && (!json_text(json_member(entry, "job"), job, sizeof(job)) || strcmp(job, "Director") != 0)) continue;
        size_t length = strlen(people);
        if (!json_text(json_member(entry, "name"), name, sizeof(name)) || length + strlen(name) + 3 > sizeof(people)) continue;
        snprintf(people + length, sizeof(people) - length, "%s%s", count++ ? ", " : "", name);
    }
    if (people[0]) app_member("director", people);
    count = 0;
    for (const char *entry = json_first(json_member(credits, "cast")); entry && count < 7; entry = json_next(entry)) {
        if (!json_text(json_member(entry, "name"), name, sizeof(name))) continue;
        app_print("%s{\"kind\":\"person\"", count++ ? "," : ",\"cast\":[");
        app_member("name", name);
        tmdb_picture("picture", "h632", json_member(entry, "profile_path"));
        app_print("}");
    }
    if (count) app_print("]");
}

/* "Alien Collection" is a name for a list. On a screen "Alien" is enough. */
static void tmdb_set_name(char *name) {
    static const char *const endings[] = {" Collection", " Koleksiyonu", " Koleksiyon", " [Seri]", " (Seri)", " Serisi", " Filmreihe", " (Filmreihe)", " (Reihe)", " Reihe", "（系列）", "系列", "合集", "（合集）"};
    size_t length = strlen(name);
    for (size_t i = 0; i < sizeof(endings) / sizeof(endings[0]); ++i) {
        size_t size = strlen(endings[i]);
        if (length <= size || strcmp(name + length - size, endings[i]) != 0) continue;
        length -= size;
        while (length > 1 && strchr(" -:", name[length - 1])) --length;
        name[length] = '\0';
        return;
    }
}

/* The films that belong together. The number is 0 for a film that stands alone. */
static void tmdb_set(const char *page) {
    const char *set = json_member(page, "belongs_to_collection");
    char name[160] = "";
    int id = json_number(json_member(set, "id"));
    if (id <= 0 || !json_text(json_member(set, "name"), name, sizeof(name))) id = 0;
    app_print(",\"set\":{\"id\":%d", id);
    if (id) {
        tmdb_set_name(name);
        app_member("name", name);
        tmdb_picture("poster", "w780", json_member(set, "poster_path"));
    }
    app_print("}");
}

static void tmdb_work(const char *page, int id, bool series) {
    char value[1600], genres[96] = "";
    app_print("{\"id\":%d,\"source\":\"TMDB\"", id);
    if (json_text(json_member(page, "overview"), value, sizeof(value))) app_member("overview", value);
    if (json_text(json_member(page, series ? "name" : "title"), value, 160)) app_member("title", value);
    if (json_text(json_member(page, series ? "first_air_date" : "release_date"), value, 16)) app_print(",\"year\":%d", atoi(value));
    const char *rating = json_member(page, "vote_average");
    if (rating && atof(rating) > 0 && json_number(json_member(page, "vote_count")) >= 5) app_print(",\"rating\":\"%.1f\"", atof(rating));
    int count = 0;
    for (const char *genre = json_first(json_member(page, "genres")); genre && count < 3; genre = json_next(genre)) {
        size_t length = strlen(genres);
        if (!json_text(json_member(genre, "name"), value, 40) || length + strlen(value) + 3 > sizeof(genres)) continue;
        snprintf(genres + length, sizeof(genres) - length, "%s%.40s", count++ ? ", " : "", value);
    }
    if (genres[0]) app_member("genres", genres);
    tmdb_picture("poster", "w780", json_member(page, "poster_path"));
    tmdb_picture("backdrop", "w1280", json_member(page, "backdrop_path"));
    tmdb_people(page, series);
    if (!series) tmdb_set(page);
}

static void tmdb_film(const char *input) {
    char name[200], language[8], path[900], text[1600];
    bool series = json_text(json_member(input, "kind"), text, 16) && strcmp(text, "series") == 0;
    int year = json_number(json_member(input, "year"));
    json_text(json_member(input, "name"), name, sizeof(name));
    json_text(json_member(input, "language"), language, sizeof(language));
    const char *locale = app_word(input, "tr-TR", "en-US", "de-DE", "zh-CN");
    int id = tmdb_search(name, year, series, locale, year != 0);
    if (!id && year) id = tmdb_search(name, year, series, locale, false);
    if (id < 0) return;
    if (!id) {
        app_print("{\"id\":0}");
        return;
    }
    int seasons[60], count = 0, episodes = 0;
    for (const char *entry = json_first(json_member(input, "seasons")); series && entry && count < 60; entry = json_next(entry)) seasons[count++] = json_number(entry);
    /* The first answer has the work itself. Seasons are long, so they come in small groups. */
    for (int first = 0; first == 0 || first < count; first += 4) {
        int used = snprintf(path, sizeof(path), "/%s/%d?language=%s&append_to_response=credits", series ? "tv" : "movie", id, locale);
        for (int i = first; i < count && i < first + 4; ++i)
            used += snprintf(path + used, sizeof(path) - (size_t)used, ",season/%d", seasons[i]);
        Download page = tmdb_fetch(path, 24 << 20);
        if (page.status != 200) {
            app_fail(app_status(page.status));
            return;
        }
        if (first == 0) tmdb_work(page.data, id, series);
        for (int i = first; i < count && i < first + 4; ++i) {
            char member[24];
            snprintf(member, sizeof(member), "season/%d", seasons[i]);
            for (const char *entry = json_first(json_member(json_member(page.data, member), "episodes")); entry; entry = json_next(entry)) {
                app_print("%s{\"season\":%d,\"episode\":%d", episodes++ ? "," : ",\"episodes\":[", seasons[i], json_number(json_member(entry, "episode_number")));
                if (json_text(json_member(entry, "name"), text, 160)) app_member("name", text);
                if (json_text(json_member(entry, "overview"), text, 700)) app_member("overview", text);
                app_print("}");
            }
        }
        free(page.data);
    }
    app_print(episodes ? "]}" : "}");
}

static void app_answer(const char *question, const char *input) {
    if (!app_setting(input, "key", tmdb_key, sizeof(tmdb_key)) || !tmdb_key_valid(tmdb_key)) {
        app_fail("refused");
        return;
    }
    if (strcmp(question, "film") == 0) tmdb_film(input);
    else if (strcmp(question, "check") == 0) {
        Download answer = tmdb_fetch("/configuration", 1 << 20);
        if (answer.status == 200) app_print("{}");
        else app_fail(app_status(answer.status));
    }
}

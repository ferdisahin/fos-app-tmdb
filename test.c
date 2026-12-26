#include "app.c"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "test.c:%d failed\n", __LINE__); return 1; } } while (0)

int main(void) {
    CHECK(tmdb_key_valid("0123456789abcdef0123456789abcdef") && !tmdb_key_valid("0123") && !tmdb_key_valid("0123456789abcdef0123456789abcde&"));
    CHECK(tmdb_score("Spider-Man: Yepyeni Bir Gün", "Spider-Man: Brand New Day", "Spider Man", 2026, 2026, false, 0) >= 60);
    CHECK(tmdb_score("Kızıl Ufuk", "Red Horizon", "Red Horizon", 2021, 2021, false, 3) >= 60);
    CHECK(tmdb_score("Kızıl Ufuk", "Red Horizon", "Red Horizon", 1990, 2021, false, 0) < 60);
    CHECK(tmdb_score("Something Else", "Something Else", "Red Horizon", 0, 0, false, 0) < 60);
    tmdb_work("{\"title\":\"A \\\"B\\\"\",\"vote_average\":7.64,\"vote_count\":9,\"genres\":[{\"name\":\"X\"},{\"name\":\"Y\"}],\"poster_path\":\"/p.jpg\",\"release_date\":\"2021-05-01\",\"backdrop_path\":\"/b.jpg\",\"credits\":{\"cast\":[{\"name\":\"P\",\"profile_path\":\"/f.jpg\"},{\"name\":\"Q\",\"profile_path\":null}],\"crew\":[{\"job\":\"Editor\",\"name\":\"E\"},{\"job\":\"Director\",\"name\":\"D\"}]}}", 5, false);
    app_print("}");
    char value[200];
    CHECK(json_skip(app_output) && json_text(json_member(app_output, "title"), value, sizeof(value)) && strcmp(value, "A \"B\"") == 0);
    CHECK(json_text(json_member(app_output, "genres"), value, sizeof(value)) && strcmp(value, "X, Y") == 0 && json_number(json_member(app_output, "year")) == 2021);
    CHECK(json_text(json_member(app_output, "director"), value, sizeof(value)) && strcmp(value, "D") == 0);
    CHECK(json_text(json_member(app_output, "backdrop"), value, sizeof(value)) && strcmp(value, "https://image.tmdb.org/t/p/w1280/b.jpg") == 0);
    const char *person = json_first(json_member(app_output, "cast"));
    CHECK(json_text(json_member(person, "picture"), value, sizeof(value)) && strcmp(value, "https://image.tmdb.org/t/p/h632/f.jpg") == 0);
    CHECK((person = json_next(person)) && json_text(json_member(person, "name"), value, sizeof(value)) && strcmp(value, "Q") == 0 && !json_member(person, "picture"));
    CHECK(json_member(json_member(app_output, "set"), "id") && json_number(json_member(json_member(app_output, "set"), "id")) == 0);
    app_length = 0;
    tmdb_work("{\"title\":\"A 2\",\"belongs_to_collection\":{\"id\":87,\"name\":\"A: B Collection\",\"poster_path\":\"/s.jpg\"}}", 6, false);
    app_print("}");
    const char *set = json_member(app_output, "set");
    CHECK(json_skip(app_output) && json_number(json_member(set, "id")) == 87 && json_text(json_member(set, "name"), value, sizeof(value)) && strcmp(value, "A: B") == 0);
    CHECK(json_text(json_member(set, "poster"), value, sizeof(value)) && strcmp(value, "https://image.tmdb.org/t/p/w780/s.jpg") == 0);
    app_length = 0;
    tmdb_work("{\"name\":\"S\",\"belongs_to_collection\":null}", 7, true);
    app_print("}");
    CHECK(json_skip(app_output) && !json_member(app_output, "set"));
    static const char *const names[][2] = {{"Görevimiz Tehlike [Seri]", "Görevimiz Tehlike"}, {"A - Filmreihe", "A"}, {"碟中谍（系列）", "碟中谍"}, {"Collection", "Collection"}, {"Üç Renk", "Üç Renk"}};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        strcpy(value, names[i][0]);
        tmdb_set_name(value);
        CHECK(strcmp(value, names[i][1]) == 0);
    }
    app_length = 0;
    app_answer("check", "{\"settings\":{\"key\":\"short\"}}");
    CHECK(strcmp(app_output, "{\"error\":\"refused\"}") == 0);
    puts("PASS");
    return 0;
}

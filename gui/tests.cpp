// Checks for the parts of the desktop app that do not need a window.
#include <cmath>
#include <iostream>
#include "geometry.h"
#include "text.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; failures++; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

int main() {
    Point m = toMetres(34.0, 72.0, 34.0, 72.0);
    CHECK(near(m.x, 0) && near(m.y, 0));
    CHECK(toMetres(34.001, 72.0, 34.0, 72.0).y > 100);          // north is positive
    CHECK(toMetres(34.0, 72.001, 34.0, 72.0).x > 80);           // east is positive

    View v = fitView({0, 0}, {100, 50}, {10, 20}, {220, 120}, 10);
    Point centre = v.toScreen({50, 25});
    CHECK(near(centre.x, 120) && near(centre.y, 80));           // middle of the box
    CHECK(v.toScreen({0, 50}).y < v.toScreen({0, 0}).y);        // screen y points down
    Point back = v.toWorld(v.toScreen({33, 7}));
    CHECK(near(back.x, 33) && near(back.y, 7));

    Point cursor{60, 40};
    Point before = v.toWorld(cursor);
    View z = zoomAt(v, cursor, 2.0f);
    Point after = z.toWorld(cursor);
    CHECK(near(before.x, after.x) && near(before.y, after.y));  // the point under the mouse stays put
    CHECK(near(z.scale, v.scale * 2));

    CHECK(near(segmentDistance({5, 3}, {0, 0}, {10, 0}), 3));
    CHECK(near(segmentDistance({-4, 3}, {0, 0}, {10, 0}), 5));  // beyond an end
    CHECK(near(segmentDistance({3, 4}, {0, 0}, {0, 0}), 5));    // zero-length road

    Point e = isometric({100, 0}), n = isometric({0, 100});
    CHECK(e.x > 0 && e.y > 0);                                  // east runs up and to the right
    CHECK(n.x < 0 && n.y > 0);                                  // north runs up and to the left
    CHECK(std::hypot(e.x, e.y) < 100);                          // the ground is foreshortened

    Point crowd[3] = {{0, 0}, {4, 0}, {200, 0}};
    bool movable[3] = {true, true, false};
    spreadApart(crowd, movable, 3, 30);
    CHECK(std::hypot(crowd[1].x - crowd[0].x, crowd[1].y - crowd[0].y) > 29);  // overlapping drawings separate
    CHECK(near(crowd[2].x, 200));                               // fixed points never move

    CHECK(sentence("GAS_LEAK") == "Gas leak");                 // no shouting codes in the panels
    CHECK(sentence("") == "");

    Area sheet{{0, 0}, {400, 300}};
    std::vector<Area> taken;
    Area first = placeLabel({200, 150}, {80, 20}, sheet, taken);
    CHECK(near(first.low.x, 160) && near(first.low.y, 140));    // free space: exactly where asked
    for (int i = 0; i < 12; i++) placeLabel({200, 150}, {80, 20}, sheet, taken);
    bool clash = false;
    for (size_t i = 0; i < taken.size(); i++)
        for (size_t j = i + 1; j < taken.size(); j++) clash = clash || overlaps(taken[i], taken[j]);
    CHECK(taken.size() == 13 && !clash);                        // a pile of labels on one spot all separate
    Area edge = placeLabel({398, 5}, {80, 20}, sheet, taken);
    CHECK(edge.low.x >= 0 && edge.high.x <= 400 && edge.low.y >= 0);   // never off the sheet

    std::cout << (failures ? "GUI TESTS FAILED\n" : "All GUI tests passed.\n");
    return failures ? 1 : 0;
}

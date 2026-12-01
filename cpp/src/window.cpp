/* Simulator windows, true field with truck and map with what model saw. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
#include "sower/window.hpp"
#include <SFML/Graphics.hpp>
#include <SFML/Config.hpp>
#include <cmath>
#include <memory>
#include <optional>
#include <sstream>
#include <vector>
#include <opencv2/core.hpp>

using namespace std;

//this file builds with SFML 2.5 and 2.6 and with SFML 3, the calls that differ are split with this
#if SFML_VERSION_MAJOR >= 3
#define SOWER_SFML3 1
#endif

namespace {

struct Frame {
    float x, y; //truck position, pixels
    int seen; //spots decided so far
};

struct Spot {
    float x, y; //position, pixels
    int state; //map state
    bool bad; //truth
};

//one photo at a spot
struct LookView {
    shared_ptr<sf::Texture> photo, patch; //shared_ptr shares one texture without copying it, a texture is a picture on the graphics card
    double pGood;
};

const float WINDOW_W = 640; //pixels, height follows field shape
const int STRIP_H = 230; //strip height under map

//everything drawing needs
struct View {
    vector<Spot> spots; //in visit order
    vector<sf::RectangleShape> objects; //black boxes
    vector<vector<LookView>> looks; //photos shown to model, per spot
    sf::Font font;
    bool hasFont = false;
    float half = 0; //half side of model square, pixels
    int width = 0, height = 0;
    Settings s;
};

//text with the font, the argument order changed in SFML 3
sf::Text make_text(const sf::Font& font, const string& words, unsigned size) {
#ifdef SOWER_SFML3
    return sf::Text(font, words, size);
#else
    return sf::Text(words, font, size);
#endif
}

//OpenCV picture to SFML texture
shared_ptr<sf::Texture> to_texture(const cv::Mat& bgr) {
    //SFML draws textures, OpenCV holds pictures, so copy pixel by pixel
    //OpenCV stores B G R, SFML wants R G B, so swap
#ifdef SOWER_SFML3
    sf::Image image(sf::Vector2u(bgr.cols, bgr.rows), sf::Color::Black);
#else
    sf::Image image;
    image.create(bgr.cols, bgr.rows);
#endif
    for (int y = 0; y < bgr.rows; y++) {
        for (int x = 0; x < bgr.cols; x++) {
            cv::Vec3b c = bgr.at<cv::Vec3b>(y, x);
#ifdef SOWER_SFML3
            image.setPixel(sf::Vector2u(x, y), sf::Color(c[2], c[1], c[0])); //c[2] is red, c[0] is blue
#else
            image.setPixel(x, y, sf::Color(c[2], c[1], c[0])); //c[2] is red, c[0] is blue
#endif
        }
    }
    shared_ptr<sf::Texture> texture = make_shared<sf::Texture>(); //make_shared makes the texture on the heap, freed when the last user is gone
    bool loaded = texture->loadFromImage(image);
    (void)loaded;
    return texture;
}

string number(double value) {
    ostringstream out;
    out.precision(2);
    out << fixed << value;
    return out.str();
}

//straight line to next spot, then stand still while it looks
vector<Frame> make_frames(const vector<Spot>& spots, int stepsPerMove, int dwell) {
    vector<Frame> frames;
    for (size_t i = 0; i < spots.size(); i++) {
        if (i > 0) {
            for (int k = 1; k <= stepsPerMove; k++) {
                float t = float(k) / stepsPerMove; //t goes 0 to 1, linear interpolation: start + (end - start) * t
                float x = spots[i - 1].x + (spots[i].x - spots[i - 1].x) * t;
                float y = spots[i - 1].y + (spots[i].y - spots[i - 1].y) * t;
                frames.push_back({x, y, int(i)});
            }
        }
        for (int d = 0; d < dwell; d++) {
            frames.push_back({spots[i].x, spots[i].y, int(i) + 1});
        }
    }
    return frames;
}

//planted or good is a green circle, bad is a red square so colour is not the only difference
void draw_decision(sf::RenderWindow& window, const Spot& spot, float size) {
    if (spot.state == BAD) {
        sf::RectangleShape box(sf::Vector2f(1.7f * size, 1.7f * size));
        box.setOrigin(sf::Vector2f(0.85f * size, 0.85f * size));
        box.setPosition(sf::Vector2f(spot.x, spot.y));
        box.setFillColor(sf::Color(200, 40, 40));
        window.draw(box);
    } else {
        sf::CircleShape dot(size);
        dot.setOrigin(sf::Vector2f(size, size));
        dot.setPosition(sf::Vector2f(spot.x, spot.y));
        if (spot.state == PLANTED) {
            dot.setFillColor(sf::Color(0, 140, 30));
        } else {
            dot.setFillColor(sf::Color(120, 200, 120));
        }
        window.draw(dot);
    }
}

//window to png
void save_picture(const sf::RenderWindow& window, const string& path) {
    sf::Texture texture;
#ifdef SOWER_SFML3
    bool made = texture.resize(window.getSize());
    (void)made;
#else
    texture.create(window.getSize().x, window.getSize().y);
#endif
    texture.update(window); //copies what the window shows into the texture, then to a png
    bool saved = texture.copyToImage().saveToFile(path);
    (void)saved;
}

//truth window, objects, model squares, red rings on mistakes, truck
void draw_truth(sf::RenderWindow& window, const View& v, const Frame& f) {
    window.clear(sf::Color::White);
    for (size_t i = 0; i < v.objects.size(); i++) {
        window.draw(v.objects[i]);
    }

    for (size_t i = 0; i < v.spots.size(); i++) {
        sf::RectangleShape patch(sf::Vector2f(2 * v.half, 2 * v.half)); //ground model judges here
        patch.setOrigin(sf::Vector2f(v.half, v.half));
        patch.setPosition(sf::Vector2f(v.spots[i].x, v.spots[i].y));
        patch.setFillColor(sf::Color::Transparent);
        patch.setOutlineColor(sf::Color(150, 150, 150));
        patch.setOutlineThickness(1);
        window.draw(patch);

        bool decided = int(i) < f.seen;
        bool wrong = decided && ((v.spots[i].bad && v.spots[i].state != BAD) || (!v.spots[i].bad && v.spots[i].state == BAD));
        if (wrong) { //mistake
            sf::CircleShape ring(v.half * 0.75f);
            ring.setOrigin(sf::Vector2f(v.half * 0.75f, v.half * 0.75f));
            ring.setPosition(sf::Vector2f(v.spots[i].x, v.spots[i].y));
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineColor(sf::Color(230, 0, 0));
            ring.setOutlineThickness(3);
            window.draw(ring);
        }
    }

    sf::CircleShape truck(v.half * 0.45f); //truck is blue circle
    truck.setOrigin(sf::Vector2f(v.half * 0.45f, v.half * 0.45f));
    truck.setPosition(sf::Vector2f(f.x, f.y));
    truck.setFillColor(sf::Color::Blue);
    window.draw(truck);
    window.display();
}

//strip under map, what model saw at last judged spot, returns title text
string draw_strip(sf::RenderWindow& window, const View& v, const Frame& f) {
    sf::RectangleShape strip(sf::Vector2f(v.width, STRIP_H));
    strip.setPosition(sf::Vector2f(0, v.height));
    strip.setFillColor(sf::Color::White);
    window.draw(strip);

    if (f.seen == 0 || size_t(f.seen) > v.looks.size() || v.looks[f.seen - 1].empty()) {
        return "";
    }

    int spotNumber = f.seen - 1;
    const vector<LookView>& looks = v.looks[spotNumber];
    float top = v.height + 12.f;

    //photo drawn 2x big and the 32 x 32 patch drawn 4x big
    for (int k = 0; k < 2; k++) {
        sf::Sprite sprite(k == 0 ? *looks[0].photo : *looks[0].patch); //sprite draws a texture, picture first then 32 x 32 patch
        float scale = 128.f / (k == 0 ? looks[0].photo : looks[0].patch)->getSize().x;
        sprite.setScale(sf::Vector2f(scale, scale));
        sprite.setPosition(sf::Vector2f(12.f + k * 140.f, top));
        window.draw(sprite);
    }

    sf::RectangleShape box(sf::Vector2f(64, 64)); //patch outline
    box.setPosition(sf::Vector2f(12.f + 32, top + 32));
    box.setFillColor(sf::Color::Transparent);
    box.setOutlineColor(sf::Color(255, 220, 0));
    box.setOutlineThickness(2);
    window.draw(box);

    double sum = 0;
    for (size_t i = 0; i < looks.size(); i++) {
        sum += looks[i].pGood;
    }
    double average = sum / looks.size();
    bool plant = average >= v.s.goodConfidence;
    bool bad = v.spots[spotNumber].bad;
    bool wrong = (plant == bad);
    int retook = int(looks.size()) - v.s.photosPerSpot;
    size_t bars = min<size_t>(looks.size(), 7); //first 7 photos get a bar

    //bar per photo, how sure ground is good
    float barX = 296, barW = 300;
    for (size_t i = 0; i < bars; i++) {
        sf::RectangleShape back(sf::Vector2f(barW, 12));
        sf::RectangleShape bar(sf::Vector2f(float(barW * looks[i].pGood), 12));
        back.setPosition(sf::Vector2f(barX, top + 104 + i * 15.f));
        back.setFillColor(sf::Color(225, 225, 225));
        bar.setPosition(back.getPosition());
        if (looks[i].pGood >= v.s.goodConfidence) {
            bar.setFillColor(sf::Color(0, 140, 30));
        } else {
            bar.setFillColor(sf::Color(200, 40, 40));
        }
        window.draw(back);
        window.draw(bar);
    }

    sf::RectangleShape tick(sf::Vector2f(2, 15.f * bars + 2)); //plant threshold
    tick.setPosition(sf::Vector2f(barX + float(barW * v.s.goodConfidence), top + 102));
    tick.setFillColor(sf::Color::Black);
    window.draw(tick);

    string decision = plant ? "PLANT" : "SKIP";
    string truth = bad ? "BAD" : "good";
    string verdict = wrong ? "WRONG" : "right";

    if (v.hasFont) {
        string words[4] = {"Spot " + to_string(spotNumber + 1) + " of " + to_string(v.spots.size()) + "  (row " + to_string(spotNumber / v.s.cols + 1) + ")",
                           to_string(looks.size()) + (looks.size() == 1 ? " photo taken" : " photos taken") + (retook > 0 ? ": model was unsure, retook " + to_string(retook) : ""),
                           "average p_good " + number(average) + "  (plant if >= " + number(v.s.goodConfidence) + ")",
                           "model: " + decision + "    truth: " + truth + "    " + verdict};
        for (int i = 0; i < 4; i++) {
            sf::Text line = make_text(v.font, words[i], i == 3 ? 17 : 14);
            line.setFillColor(i == 3 && wrong ? sf::Color(200, 0, 0) : sf::Color::Black);
            line.setStyle(i == 3 ? sf::Text::Bold : sf::Text::Regular);
            line.setPosition(sf::Vector2f(barX, top + i * 22.f));
            window.draw(line);
        }

        sf::Text captions[3] = {make_text(v.font, "camera photo", 11), make_text(v.font, "patch judged", 11), make_text(v.font, "p_good of each photo", 11)};
        captions[0].setPosition(sf::Vector2f(12, top + 132));
        captions[1].setPosition(sf::Vector2f(152, top + 132));
        captions[2].setPosition(sf::Vector2f(barX, top + 94 + 15.f * bars + 12));
        for (int i = 0; i < 3; i++) {
            captions[i].setFillColor(sf::Color(90, 90, 90));
            window.draw(captions[i]);
        }
    }

    return "Spot " + to_string(spotNumber + 1) + " of " + to_string(v.spots.size()) + ": average p_good " + number(average) + " (plant if >= " +
           number(v.s.goodConfidence) + ") -> " + decision + ", ground is " + truth + "  " + verdict;
}

//map window, decisions so far and strip, returns title
string draw_map(sf::RenderWindow& window, const View& v, const Frame& f) {
    window.clear(sf::Color(235, 235, 235));
    for (size_t i = 0; i < v.spots.size(); i++) {
        if (int(i) < f.seen) {
            draw_decision(window, v.spots[i], v.half * 0.4f);
        } else { //not visited, grey dot
            sf::CircleShape unseen(3);
            unseen.setOrigin(sf::Vector2f(3, 3));
            unseen.setPosition(sf::Vector2f(v.spots[i].x, v.spots[i].y));
            unseen.setFillColor(sf::Color(170, 170, 170));
            window.draw(unseen);
        }
    }
    string headline = draw_strip(window, v, f);
    window.display();
    return headline;
}

} //end of helpers


void show_window(const Field& field, const SpotMap& map, const Trace& trace, const Settings& s, int speed, const string& snapshotPrefix,
                 int snapshotSpot) {
    View v;
    v.s = s;
    float pxPerM = WINDOW_W / float(s.fieldW_m);
    v.width = int(WINDOW_W);
    v.height = int(s.fieldH_m * pxPerM);
    v.half = float(s.lookHalf_m * pxPerM);

    //spots in visit order
    for (int visit = 0; visit < s.rows * s.cols; visit++) {
        int row, col;
        double x, y;
        SpotMap::spot_of_visit(visit, s.cols, row, col);
        field.spot_xy(row, col, x, y);
        v.spots.push_back({float(x * pxPerM), float(y * pxPerM), map.get(row, col), field.spot_is_bad(row, col)});
    }

    //black boxes are the objects
    float cell = float(s.cell_m * pxPerM);
    for (int r = 0; r < field.rows(); r++) {
        for (int c = 0; c < field.cols(); c++) {
            if (field.cell(r, c) == 0) {
                continue;
            }
            sf::RectangleShape box(sf::Vector2f(cell + 1.0f, cell + 1.0f));
            box.setPosition(sf::Vector2f(c * cell, r * cell));
            box.setFillColor(sf::Color::Black);
            v.objects.push_back(box);
        }
    }

    //photos shown to model
    v.looks.resize(trace.visits.size());
    for (size_t i = 0; i < trace.visits.size(); i++) {
        for (size_t k = 0; k < trace.visits[i].size(); k++) {
            const Look& look = trace.visits[i][k];
            v.looks[i].push_back({to_texture(look.photo), to_texture(Classifier::prepare(look.photo)), look.pGood});
        }
    }

    //text needs font file, bars work without
    const char* fontFiles[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/dejavu/DejaVuSans.ttf",
                               "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", "/mnt/c/Windows/Fonts/arial.ttf"};
    for (int i = 0; i < 4; i++) {
        #ifdef SOWER_SFML3
        v.hasFont = v.hasFont || v.font.openFromFile(fontFiles[i]);
#else
        v.hasFont = v.hasFont || v.font.loadFromFile(fontFiles[i]);
#endif
    }

    //two windows side by side
    sf::VideoMode desktop = sf::VideoMode::getDesktopMode(); //screen size, used to put the two windows side by side
#ifdef SOWER_SFML3
    int screenW = int(desktop.size.x), screenH = int(desktop.size.y);
    sf::RenderWindow truth(sf::VideoMode(sf::Vector2u(v.width, v.height)), "MTE301 S.O.W.E.R. ground truth", sf::Style::Titlebar | sf::Style::Close);
    sf::RenderWindow mapped(sf::VideoMode(sf::Vector2u(v.width, v.height + STRIP_H)), "S.O.W.E.R. map built by the truck", sf::Style::Titlebar | sf::Style::Close);
#else
    int screenW = int(desktop.width), screenH = int(desktop.height);
    sf::RenderWindow truth(sf::VideoMode(v.width, v.height), "MTE301 S.O.W.E.R. ground truth", sf::Style::Titlebar | sf::Style::Close);
    sf::RenderWindow mapped(sf::VideoMode(v.width, v.height + STRIP_H), "S.O.W.E.R. map built by the truck", sf::Style::Titlebar | sf::Style::Close);
#endif
    int top = screenH / 2 - v.height / 2;
    truth.setPosition(sf::Vector2i(screenW / 2 - v.width - 5, top));
    mapped.setPosition(sf::Vector2i(screenW / 2 + 5, top));
    truth.setFramerateLimit(60 * speed); //frames per second, higher speed means faster replay

    vector<Frame> frames = make_frames(v.spots, 45, 30);
    size_t frame = 0;
    if (!snapshotPrefix.empty()) { //start at last frame of wanted spot
        int wanted = int(v.spots.size());
        if (snapshotSpot > 0) {
            wanted = snapshotSpot;
        }
        for (size_t i = 0; i < frames.size(); i++) {
            if (frames[i].seen == wanted) {
                frame = i;
            }
        }
    }

    bool paused = false;
    int shownSeen = -1;

    while (truth.isOpen() && mapped.isOpen()) {
        //keys and closing
        sf::RenderWindow* both[2] = {&truth, &mapped};
        for (int w = 0; w < 2; w++) {
#ifdef SOWER_SFML3
            while (const optional<sf::Event> event = both[w]->pollEvent()) { //pollEvent gets key presses and clicks the user made, one at a time
                const sf::Event::KeyPressed* pressed = event->getIf<sf::Event::KeyPressed>();
                bool key = pressed != nullptr;
                sf::Keyboard::Key code = key ? pressed->code : sf::Keyboard::Key::Unknown;
                bool closed = event->is<sf::Event::Closed>();
#else
            sf::Event event;
            while (both[w]->pollEvent(event)) { //pollEvent gets key presses and clicks the user made, one at a time
                bool key = event.type == sf::Event::KeyPressed;
                sf::Keyboard::Key code = key ? event.key.code : sf::Keyboard::Unknown;
                bool closed = event.type == sf::Event::Closed;
#endif
                if (closed || (key && code == sf::Keyboard::Key::Escape)) {
                    truth.close();
                    mapped.close();
                } else if (key && code == sf::Keyboard::Key::P) {
                    paused = !paused;
                    shownSeen = -1;
                } else if (key && paused && code == sf::Keyboard::Key::Left && frame > 0) {
                    frame--;
                } else if (key && paused && code == sf::Keyboard::Key::Right && frame + 1 < frames.size()) {
                    frame++;
                }
            }
        }
        if (!truth.isOpen()) {
            break;
        }

        const Frame& f = frames[frame];
        draw_truth(truth, v, f);
        string headline = draw_map(mapped, v, f);

        //update titles only when spot changes
        if (shownSeen != f.seen) {
            shownSeen = f.seen;
            if (headline.empty()) {
                headline = "S.O.W.E.R. map built by the truck";
            }
            mapped.setTitle(headline);
            if (paused) {
                truth.setTitle("PAUSED. Press p to unpause. Left/right keys step in time.");
            } else {
                truth.setTitle("MTE301 S.O.W.E.R. ground truth: " + to_string(f.seen) + " of " + to_string(v.spots.size()) + " spots decided (p = pause)");
            }
        }

        if (!snapshotPrefix.empty()) {
            save_picture(truth, snapshotPrefix + "_truth.png");
            save_picture(mapped, snapshotPrefix + "_map.png");
            return;
        }

        if (!paused && frame + 1 < frames.size()) {
            frame++;
        }
    }
}

#pragma once
#include "../Page.h"
#include "../net.h"
#include <time.h>

// "AI Pulse": nerdy LLM-world data from free public APIs (no keys).
//  Status  - Claude / OpenAI / GitHub / Cloudflare status pages
//  Models  - Hugging Face trending models
//  Papers  - Hugging Face daily papers (most upvoted)
//  HN      - Hacker News AI stories from the last day
//  Repos   - hottest new LLM repos on GitHub this week
class AiPage : public Page {
  static const int VIEWS = 5, ROWS = 5;
  const char* names[VIEWS] = {"Status", "Models", "Papers", "HN", "Repos"};
  struct Row { String title, sub; uint16_t dot = 0; };
  Row rows[VIEWS][ROWS]; int count[VIEWS] = {0};
  String err[VIEWS];
  unsigned long fetchedAt[VIEWS] = {0};
  int view = 0;
  bool pending = false;

  static const int TAB_Y = PAGE_Y + 3, TAB_H = 28, LIST_Y = PAGE_Y + 36, ROW_H = 34;

public:
  const char* title() override { return "AI Pulse"; }
  uint16_t color() override { return 0x07FF; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    // a little neural net
    int xs[3] = {cx - 12, cx, cx + 12}; int ys[3][3] = {{cy - 10, cy, cy + 10}, {cy - 5, cy + 5, -1}, {cy, -1, -1}};
    for (int a = 0; a < 3; a++) for (int b = 0; b < 2; b++) if (ys[0][a] >= 0 && ys[1][b] >= 0) tft.drawLine(xs[0], ys[0][a], xs[1], ys[1][b], c);
    for (int b = 0; b < 2; b++) tft.drawLine(xs[1], ys[1][b], xs[2], ys[2][0], c);
    for (int a = 0; a < 3; a++) tft.fillCircle(xs[0], ys[0][a], 3, c);
    for (int b = 0; b < 2; b++) tft.fillCircle(xs[1], ys[1][b], 3, c);
    tft.fillCircle(xs[2], ys[2][0], 4, c);
  }
  String tileInfo() override {
    if (!count[0]) return "";
    return rows[0][0].dot == C_GOOD ? "Claude OK" : "Claude !";
  }

  bool update(bool visible) override {
    // Status refreshes every 5 min in the background; other views when shown and older than 30 min
    if (millis() - fetchedAt[0] > 300000UL || !fetchedAt[0]) { fetch(0); return visible && view == 0; }
    if (visible && (pending || !fetchedAt[view] || millis() - fetchedAt[view] > 1800000UL)) {
      pending = false; fetch(view); return true;
    }
    return false;
  }

  void draw() override {
    for (int i = 0; i < VIEWS; i++) drawButton(4 + i * 63, TAB_Y, 60, TAB_H, names[i], 0x07FF, i == view);
    drawList();
  }

  void onTap(int16_t x, int16_t y) override {
    if (y >= TAB_Y && y < TAB_Y + TAB_H) {
      view = constrain((x - 4) / 63, 0, VIEWS - 1);
      nav::redraw();
      if (!fetchedAt[view] || millis() - fetchedAt[view] > 1800000UL) pending = true;
      return;
    }
    fetchedAt[view] = 0; pending = true;   // tap the list = refresh
    tft.setTextDatum(BR_DATUM); tft.setTextColor(C_DIM, C_BG); tft.drawString("refreshing...", 316, 238, 1);
  }

private:
  void drawList() {
    tft.fillRect(0, LIST_Y, 320, 240 - LIST_Y, C_BG);
    if (!count[view]) {
      tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM, C_BG);
      tft.drawString(err[view].length() ? err[view] : String("Loading..."), 160, 140, 2);
      return;
    }
    for (int i = 0; i < count[view]; i++) {
      Row& r = rows[view][i];
      int y = LIST_Y + i * ROW_H;
      int x = 8;
      if (r.dot) { tft.fillCircle(14, y + 9, 5, r.dot); x = 26; }
      else { tft.setTextDatum(TL_DATUM); tft.setTextColor(0x07FF, C_BG); tft.drawString(String(i + 1), 6, y + 2, 2); x = 22; }
      tft.setTextDatum(TL_DATUM); tft.setTextColor(C_FG, C_BG);
      tft.drawString(fit(r.title, 312 - x, 2), x, y + 1, 2);
      tft.setTextColor(C_DIM, C_BG);
      tft.drawString(fit(r.sub, 312 - x, 1), x, y + 19, 1);
    }
  }

  static String fit(String s, int w, int font) {
    if (tft.textWidth(s, font) <= w) return s;
    while (s.length() > 1 && tft.textWidth(s + "..", font) > w) s.remove(s.length() - 1);
    return s + "..";
  }

  static String k(long n) {
    if (n >= 1000000) return String(n / 1e6, 1) + "M";
    if (n >= 1000) return String(n / 1e3, 1) + "k";
    return String(n);
  }

  void fetch(int v) {
    fetchedAt[v] = millis();
    int n = 0;
    Row* R = rows[v];
    JsonDocument doc;
    switch (v) {
      case 0: {  // status pages (Atlassian Statuspage format)
        const char* svc[4][2] = {{"Claude", "https://status.claude.com/api/v2/status.json"},
                                 {"OpenAI", "https://status.openai.com/api/v2/status.json"},
                                 {"GitHub", "https://www.githubstatus.com/api/v2/status.json"},
                                 {"Cloudflare", "https://www.cloudflarestatus.com/api/v2/status.json"}};
        for (int i = 0; i < 4; i++) {
          doc.clear();
          R[n].title = svc[i][0];
          if (net::getJson(svc[i][1], doc, "{\"status\":true}")) {
            String ind = doc["status"]["indicator"] | "unknown";
            R[n].sub = doc["status"]["description"] | "";
            R[n].dot = ind == "none" ? C_GOOD : ind == "minor" ? TFT_YELLOW : ind == "unknown" ? C_DIM : C_BAD;
          } else { R[n].sub = "couldn't reach status page"; R[n].dot = C_DIM; }
          n++;
        }
        break;
      }
      case 1: {  // Hugging Face trending models
        if (!net::getJson("https://huggingface.co/api/models?sort=trendingScore&limit=5", doc,
                          "[{\"id\":true,\"likes\":true,\"downloads\":true,\"pipeline_tag\":true}]")) break;
        for (JsonObject m : doc.as<JsonArray>()) {
          if (n >= ROWS) break;
          R[n].title = m["id"] | "?";
          R[n].sub = String(m["pipeline_tag"] | "model") + "  |  " + k(m["likes"] | 0) + " likes  |  " + k(m["downloads"] | 0) + " downloads";
          R[n].dot = 0; n++;
        }
        break;
      }
      case 2: {  // Hugging Face daily papers
        if (!net::getJson("https://huggingface.co/api/daily_papers?limit=12", doc,
                          "[{\"paper\":{\"title\":true,\"upvotes\":true},\"numComments\":true}]")) break;
        // pick the 5 most upvoted
        JsonArray a = doc.as<JsonArray>();
        bool used[12] = {false};
        for (int pick = 0; pick < ROWS; pick++) {
          int best = -1, bestUp = -1, i = 0;
          for (JsonObject p : a) { int up = p["paper"]["upvotes"] | 0; if (i < 12 && !used[i] && up > bestUp) { best = i; bestUp = up; } i++; }
          if (best < 0) break;
          used[best] = true;
          JsonObject p = a[best];
          String t = p["paper"]["title"] | "?"; t.replace("\n", " ");
          R[n].title = t;
          R[n].sub = String(bestUp) + " upvotes  |  " + String(p["numComments"] | 0) + " comments";
          R[n].dot = 0; n++;
        }
        break;
      }
      case 3: {  // Hacker News, AI stories in the last 24 h
        long since = (long)time(nullptr) - 86400;
        String url = "https://hn.algolia.com/api/v1/search?query=AI%20LLM&optionalWords=AI%20LLM&tags=story&hitsPerPage=5"
                     "&numericFilters=points%3E40,created_at_i%3E" + String(since);
        if (!net::getJson(url, doc, "{\"hits\":[{\"title\":true,\"points\":true,\"num_comments\":true}]}")) break;
        for (JsonObject h : doc["hits"].as<JsonArray>()) {
          if (n >= ROWS) break;
          R[n].title = h["title"] | "?";
          R[n].sub = String(h["points"] | 0) + " points  |  " + String(h["num_comments"] | 0) + " comments";
          R[n].dot = 0; n++;
        }
        break;
      }
      case 4: {  // GitHub: most-starred LLM repos created in the last 7 days
        time_t t = time(nullptr) - 7 * 86400; struct tm g; gmtime_r(&t, &g);
        char d[11]; strftime(d, sizeof(d), "%Y-%m-%d", &g);
        String url = String("https://api.github.com/search/repositories?q=llm+created:%3E") + d + "&sort=stars&order=desc&per_page=5";
        if (!net::getJson(url, doc, "{\"items\":[{\"full_name\":true,\"stargazers_count\":true,\"language\":true,\"description\":true}]}")) break;
        for (JsonObject r : doc["items"].as<JsonArray>()) {
          if (n >= ROWS) break;
          R[n].title = r["full_name"] | "?";
          R[n].sub = k(r["stargazers_count"] | 0) + " stars  |  " + String(r["language"] | "") + "  " + String(r["description"] | "");
          R[n].dot = 0; n++;
        }
        break;
      }
    }
    if (n) count[v] = n;
    err[v] = n ? "" : "Couldn't load, tap to retry";
  }
};

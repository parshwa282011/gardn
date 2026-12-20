#ifdef WASM_SERVER
#include <Server/Client.hh>
#include <Server/Master.hh>
#include <Server/PetalTracker.hh>
#include <Server/Server.hh>

#include <Shared/Config.hh>
#include <Shared/Map.hh>

#include <iostream>
#include <string>
#include <unordered_map>

#include <emscripten.h>

std::unordered_map<int, WebSocket *> WS_MAP;

size_t const MAX_BUFFER_LEN = 1024;
static uint8_t INCOMING_BUFFER[MAX_BUFFER_LEN] = {0};

extern "C" {
    void on_connect(int ws_id) {
        std::printf("client connect: [%d]\n", ws_id);
        WebSocket *ws = new WebSocket(ws_id);
        WS_MAP.insert({ws_id, ws});
    }

    void on_disconnect(int ws_id, int reason) {
        auto iter = WS_MAP.find(ws_id);
        if (iter == WS_MAP.end()) {
            std::printf("unknown ws disconnect: [%d]", ws_id);
            return;
        }
        std::printf("client disconnect: [%d]\n", ws_id);
        Client::on_disconnect(iter->second, reason, {});
        delete iter->second;
        WS_MAP.erase(ws_id);
    }

    void on_message(int ws_id, uint32_t len) {
        auto iter = WS_MAP.find(ws_id);
        //WebSocket *ws = WS_MAP[ws_id];
        if (iter == WS_MAP.end()) return;
        std::string_view message(reinterpret_cast<char const *>(INCOMING_BUFFER), len);
        Client::on_message(iter->second, message, 0);
    }

    void tick() {
        Server::tick();
    }

    // The host asks the master about a player (Master::request_account); saves
    // come back one call each, then the verdict.
    std::unordered_map<int, std::vector<PlayerProgress>> LOADING_SAVES;

    void account_save(int ws_id, uint32_t hi, uint32_t lo, uint32_t score, uint8_t *loadout) {
        PlayerProgress progress = {};
        progress.restore_id = (static_cast<uint64_t>(hi) << 32) | lo;
        progress.score = score;
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            progress.loadout[i] = loadout[i] < PetalID::kNumPetals ? loadout[i] : PetalID::kNone;
        LOADING_SAVES[ws_id].push_back(progress);
    }

    // status: 1 accepted, 2 expired, 3 master unreachable, anything else refused; 16 is added
    // when the account is a developer (accounts.is_dev on the master)
    void account_loaded(int ws_id, int status) {
        bool const is_dev = (status & 16) != 0;
        status &= 15;
        std::vector<PlayerProgress> saves = std::move(LOADING_SAVES[ws_id]);
        LOADING_SAVES.erase(ws_id);
        auto iter = WS_MAP.find(ws_id);
        if (iter == WS_MAP.end()) return; // the player left while we waited
        iter->second->getUserData()->on_account(status, saves, is_dev);
    }

    // The answer to Master::request_restore: the save it hands over (if any)
    // and then the verdict. 1 here it is, 4 gone from the master, 3 trouble
    std::unordered_map<int, PlayerProgress> RESTORED_SAVES;

    void restore_save(int ws_id, uint32_t hi, uint32_t lo, uint32_t score, uint8_t *loadout) {
        PlayerProgress progress = {};
        progress.restore_id = (static_cast<uint64_t>(hi) << 32) | lo;
        progress.score = score;
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            progress.loadout[i] = loadout[i] < PetalID::kNumPetals ? loadout[i] : PetalID::kNone;
        RESTORED_SAVES[ws_id] = progress;
    }

    void restore_done(int ws_id, int status) {
        auto saved = RESTORED_SAVES.find(ws_id);
        bool have = saved != RESTORED_SAVES.end();
        PlayerProgress progress = have ? saved->second : PlayerProgress{};
        if (have) RESTORED_SAVES.erase(saved);
        auto iter = WS_MAP.find(ws_id);
        if (iter == WS_MAP.end()) return; // the player left; the host put the save back
        iter->second->getUserData()->on_restore(have ? status : (status == 1 ? 3 : status), have ? &progress : nullptr);
    }

    void sigusr2() {
        Server::is_draining = true;
    }

    bool restore_player(uint8_t gamemode, EntityID::hash_type hash, EntityID::id_type id, uint32_t score, PetalID::T *loadout_ids) {
        if (gamemode >= Gamemode::kNumGamemodes) return false;
        GameInstance *game = Server::games.find(gamemode);
        if (game == nullptr) return false;
        Simulation *sim = &game->simulation;
        if (id >= ENTITY_CAP) return false;
        EntityID player_id = EntityID(id, hash);
        if (!sim->ent_alive(player_id)) return false;
        Entity &player = sim->get_ent(player_id);
        if (!player.has_component(kFlower) || player.has_component(kMob)) return false;
        uint32_t loadout_count = loadout_slots_at_level(score_to_level(score));
        for (uint32_t i = 0; i < loadout_count + MAX_SLOT_COUNT; ++i)
            if (loadout_ids[i] >= PetalID::kNumPetals) return false;

        player.set_score(score);
        player.set_loadout_count(loadout_count);
        player.immunity_ticks = 3 * TPS;
        uint32_t difficulty = MAP_DATA[Map::get_zone_from_pos(player.get_x(), player.get_y())].difficulty;
        uint32_t power = Map::difficulty_at_level(score_to_level(score));
        if (difficulty < power) {
            ZoneDefinition const &zone = MAP_DATA[Map::get_suitable_difficulty_zone(power)];
            player.set_x(0.99 * zone.left + 0.01 * zone.right);
        }
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i) {
            PetalTracker::remove_petal(player.get_loadout_ids(i));
            player.set_loadout_ids(i, PetalID::kNone);
        }
        for (uint32_t i = 0; i < MAX_SLOT_COUNT; ++i) {
            LoadoutSlot &slot = player.loadout[i];
            slot.update_id(sim, PetalID::kNone);
        }
        for (uint32_t i = 0; i < loadout_count + MAX_SLOT_COUNT; ++i) {
            player.set_loadout_ids(i, loadout_ids[i]);
            PetalTracker::add_petal(loadout_ids[i]);
        }
        for (uint32_t i = 0; i < loadout_count; ++i) {
            LoadoutSlot &slot = player.loadout[i];
            slot.update_id(sim, loadout_ids[i]);
            slot.force_reload();
        }
        return true;
    }
}

WebSocketServer::WebSocketServer() {
    EM_ASM({
        const WSS = require("ws");
        const http = require("http");
        const fs = require("fs");
        const server = http.createServer(function(req, res) {
            let encodeType = "text/html";
            let file = "index.html";
            switch (req.url) {
                case "/":
                    break;
                case "/gardn-client.js":
                    encodeType = "application/javascript";
                    file = "gardn-client.js";
                    break;
                case "/gardn-client.wasm":
                    encodeType = "application/wasm";
                    file = "gardn-client.wasm";
                    break;
                default:
                    file = "";
                    break;
            }
            if (fs.existsSync(file)) {            
                res.writeHead(200, {"Content-Type": encodeType});
                res.end(fs.readFileSync(file));
                return;
            }
            res.writeHead(404, {"Content-Type": encodeType});
            res.end();
        });

        server.listen($0, function() {
            console.log("Server running at http://localhost:"+$0);
        });
        Module.server = server;
        
        const wss = new WSS.Server({ "server": server });
        Module.ws_connections = {};
        let curr_id = 0;
        wss.on("connection", function(ws, req) {
            const ws_id = curr_id;
            Module.ws_connections[ws_id] = ws;
            _on_connect(ws_id);
            curr_id = (curr_id + 1) | 0;
            ws.on("message", function(message) {
                let data = new Uint8Array(message);
                const len = data.length > $2 ? $2 : data.length;
                data = data.subarray(0, len);
                HEAPU8.set(data, $1);
                _on_message(ws_id, len);
            });
            ws.on("close", function(reason) {
                _on_disconnect(ws_id, reason);
                delete Module.ws_connections[ws_id];
            });
        })
    }, SERVER_PORT, INCOMING_BUFFER, MAX_BUFFER_LEN);
}

void Server::init() {
    Master::init();
    EM_ASM({
        globalThis.Module = Module;
        process.on("SIGUSR2", () => {
            console.log("closing...");
            require("inspector").close(); // might block
            _sigusr2();
            Module.master.flush(); // a draining server saves what it holds now
        });
        for (const signal of ["SIGINT", "SIGTERM"]) {
            process.on(signal, () => {
                console.log(signal + ": saving and exiting...");
                Module.master.flush().finally(() => process.exit(0));
            });
        }
        process.on("exit", () => {
            console.log("exiting...");
        });
    });

    // TDM and the sandbox are made when somebody goes there (Server::Games)
    Server::games.open(Gamemode::kFFA);
    Server::run();
}

void Server::run() {
    EM_ASM({
        const period = $0;
        let next = performance.now() + period;
        const loop = function() {
            let now = performance.now();
            let ran = 0;
            while (now >= next && ran < 2) {
                _tick();
                next += period;
                ++ran;
                now = performance.now();
            }
            if (now - next > 5 * period) next = now + period;
            Module.tickTimer = setTimeout(loop, Math.max(0, next - now));
        };
        Module.tickTimer = setTimeout(loop, period);
    }, 1000 / TPS);
}

void Server::stop() {
    Server::is_stopping = true;
    std::cout << "stopping...\n";
    Master::flush();
    EM_ASM({
        Module.server.close();
        for (const ws_id in Module.ws_connections) {
            const ws = Module.ws_connections[ws_id];
            ws.close(1001, "Shutting Down");
        }
        clearTimeout(Module.tickTimer);
    });
}

void Client::send_packet(uint8_t const *packet, size_t size) {
    if (ws == nullptr) return;
    ws->send(packet, size);
}

WebSocket::WebSocket(int id) : ws_id(id) {
    client.ws = this;
}

void WebSocket::send(uint8_t const *packet, size_t size) {
    EM_ASM({
        if (!Module.ws_connections || !Module.ws_connections[$0]) return;
        const ws = Module.ws_connections[$0];
        ws.send(HEAPU8.subarray($1,$1+$2));
    }, ws_id, packet, size);
}

void WebSocket::end(int code, std::string const &message) {
    EM_ASM({
        if (!Module.ws_connections || !Module.ws_connections[$0]) return;
        const ws = Module.ws_connections[$0];
        ws.close($1, UTF8ToString($2));
    }, ws_id, code, message.c_str());
}

Client *WebSocket::getUserData() {
    return &client;
}

// ---------------------------------------------------------------- master

// The JS host for the master link. EM_JS (unlike EM_ASM) takes commas in the
// body, which this much JavaScript needs.
extern "C" {
EM_JS(void, master_init_js, (), {
        const fs = require("fs");
        /* .env next to the server (written by the deployment scripts); real */
        /* environment variables win */
        try {
            fs.readFileSync(".env", "utf8").split("\n").forEach(function(line) {
                const i = line.indexOf("=");
                if (i <= 0) return;
                const key = line.slice(0, i).trim();
                let value = line.slice(i + 1).trim();
                if (value.length > 1 && value[0] === String.fromCharCode(34) && value[value.length - 1] === value[0])
                    value = value.slice(1, -1);
                if (key && key[0] !== "#" && process.env[key] === undefined)
                    process.env[key] = value;
            });
        } catch (e) {}
        const M = Module.master = {
            url: (process.env["MASTER_URL"] || "http://127.0.0.1:55554"),
            secret: process.env["SERVER_SECRET"] || "",
            /* only what could not be sent yet: uuid -> { add: Map(id -> save), remove: Set(id), tries, kills, best } */
            pending: new Map(),
            mythic: [], /* petal ids of the Mythic rarity (Master::init), the master adds them up */
            chain: Promise.resolve()
        };
        while (M.url.endsWith("/")) M.url = M.url.slice(0, -1);
        if (!M.secret)
            console.log("SERVER_SECRET is not set: accounts will not work");

        /* a master on another machine: its certificate has to be signed by ours, and is
           checked against this name (the address may be a bare IP) */
        const ca = process.env["MASTER_CA"] ? fs.readFileSync(process.env["MASTER_CA"]) : null;
        M.call = function(path, body) {
            return new Promise(function(resolve, reject) {
                const text = JSON.stringify(body);
                const to = new URL(M.url + path);
                const options = {
                    "method": "POST",
                    "headers": { "content-type": "application/json", "content-length": Buffer.byteLength(text), "x-server-secret": M.secret }
                };
                if (to.protocol === "https:") {
                    if (ca) options["ca"] = ca;
                    if (process.env["MASTER_TLS_NAME"]) options["servername"] = process.env["MASTER_TLS_NAME"];
                }
                const req = require(to.protocol === "https:" ? "https" : "http").request(to, options, function(r) {
                    const chunks = [];
                    r.on("data", function(c) { chunks.push(c); });
                    r.on("end", function() {
                        let j = {};
                        try { j = JSON.parse(Buffer.concat(chunks).toString()); } catch (e) {}
                        resolve([r.statusCode, j]);
                    });
                });
                req.setTimeout(15000, function() { req.destroy(new Error("timed out")); });
                req.on("error", reject);
                req.end(text);
            });
        };
        /* MASTER_READONLY=1 (a test server): the master is only asked who a player is and
           what saves they have. What happens here stays in this process until it stops */
        M.readonly = process.env["MASTER_READONLY"] === "1";
        M.local = new Map(); /* uuid -> what changed here and what the master listed */
        M.overlay = function(uuid) {
            let o = M.local.get(uuid);
            if (!o) { o = { add: new Map(), remove: new Set(), seen: new Map() }; M.local.set(uuid, o); }
            return o;
        };
        if (M.readonly)
            console.log("MASTER_READONLY: progress is not saved to the accounts");
        /* the 3 highest of a list of scores, highest first */
        M.top3 = function(list) { return list.slice().sort(function(a, b) { return b - a; }).slice(0, 3); };
        /* Guests (the page made up the login, see public/index.html): their saves stay in
           this process only, and are dropped 30 minutes after the guest left. The master
           and the leaderboards never hear of them */
        M.guests = new Map(); /* uuid -> { secret, saves: Map(id -> save), ws, left } */
        M.isGuest = function(uuid) { return /^00000000-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/.test(uuid); };
        setInterval(function() {
            const now = Date.now();
            M.guests.forEach(function(g, uuid) {
                if (Module.ws_connections[g.ws]) g.left = now;
                else if (now - g.left > 30 * 60000) M.guests.delete(uuid);
            });
        }, 60000).unref();
        M.entry = function(uuid) {
            /* kills and scores of a guest go nowhere */
            if (M.isGuest(uuid)) return { add: new Map(), remove: new Set(), tries: 0, kills: 0, best: 0, deaths: [] };
            let e = M.pending.get(uuid);
            if (!e) { e = { add: new Map(), remove: new Set(), tries: 0, kills: 0, best: 0, deaths: [] }; M.pending.set(uuid, e); }
            return e;
        };
        /* put changes back after a failed send (newer changes win) */
        M.requeue = function(uuid, old) {
            if (++old.tries > 5) {
                console.log("giving up on saves of " + uuid);
                return;
            }
            const cur = M.entry(uuid);
            cur.tries = Math.max(cur.tries, old.tries);
            cur.kills += old.kills;
            cur.best = Math.max(cur.best, old.best);
            cur.deaths = M.top3(cur.deaths.concat(old.deaths || []));
            old.add.forEach(function(save, id) {
                if (!cur.remove.has(id) && !cur.add.has(id)) cur.add.set(id, save);
            });
            old.remove.forEach(function(id) { cur.remove.add(id); });
        };
        /* one flush at a time; `only` = a single account (used before loading it) */
        M.flush = function(only) {
            M.chain = M.chain.then(async function() {
                const taken = [];
                M.pending.forEach(function(e, uuid) { if (!only || uuid === only) taken.push([uuid, e]); });
                if (!taken.length) return;
                taken.forEach(function(t) { M.pending.delete(t[0]); });
                if (M.readonly) {
                    taken.forEach(function(t) {
                        const o = M.overlay(t[0]);
                        t[1].remove.forEach(function(id) { o.add.delete(id); o.remove.add(id); });
                        t[1].add.forEach(function(save, id) { o.remove.delete(id); o.add.set(id, save); });
                    });
                    return;
                }
                const changes = taken.map(function(t) {
                    const c = { "uuid": t[0], "add": Array.from(t[1].add.values()), "remove": Array.from(t[1].remove) };
                    /* kills since the last report; the master adds up the saves itself */
                    if (t[1].kills) c["kills"] = t[1].kills;
                    /* the highest score a flower of the account died with since the last report */
                    if (t[1].best) c["best_seen"] = t[1].best;
                    /* the 3 highest of them, for the "Top scores" leaderboard */
                    if (t[1].deaths.length) c["death_scores"] = t[1].deaths;
                    if (t[1].add.size || t[1].remove.size) c["mythic_ids"] = M.mythic;
                    return c;
                });
                let status = 0, j = {};
                try { [status, j] = await M.call("/srv/gardn/flush", { "changes": changes }); }
                catch (e) { console.log("master unreachable while saving:", e.message); }
                if (status !== 200) {
                    taken.forEach(function(t) { M.requeue(t[0], t[1]); });
                    return;
                }
                const failed = new Set(j["failed"] || []);
                taken.forEach(function(t) { if (failed.has(t[0])) M.requeue(t[0], t[1]); });
                console.log("saved progress of " + (taken.length - failed.size) + " account(s)");
            }).catch(function(e) { console.log("flush error:", e); });
            return M.chain;
        };
        /* a new progress save goes to the master at once; it stays here only if that fails */
        M.save = function(uuid, save) {
            if (M.isGuest(uuid)) {
                const g = M.guests.get(uuid);
                if (g) g.saves.set(save["save_id"], save);
                return Promise.resolve();
            }
            const e = M.entry(uuid);
            e.remove.delete(save["save_id"]);
            e.add.set(save["save_id"], save);
            return M.flush(uuid);
        };
        /* restoring a save: the master removes it and hands it over in one step */
        M.take = async function(wsId, uuid, id) {
            let status = 3, save = null;
            try {
                if (M.isGuest(uuid)) {
                    const g = M.guests.get(uuid);
                    save = (g && g.saves.get(id)) || null;
                    status = save ? 1 : 4;
                    if (save) g.saves.delete(id);
                } else {
                await M.flush(uuid); /* a save made a moment ago has to be there */
                if (M.readonly) {
                    const o = M.overlay(uuid);
                    save = o.add.get(id) || (!o.remove.has(id) && o.seen.get(id)) || null;
                    status = save ? 1 : 4;
                    if (save) { o.add.delete(id); o.remove.add(id); }
                } else {
                    const r = await M.call("/srv/gardn/take", { "uuid": uuid, "save_id": id, "mythic_ids": M.mythic });
                    if (r[0] === 200 && r[1]["ok"]) { status = 1; save = r[1]["save"]; }
                    else if (r[0] === 404) status = 4;
                }
                }
            } catch (e) { console.log("master unreachable:", e.message); }
            if (status === 1 && !Module.ws_connections[wsId]) {
                /* the player left while we waited: the save goes back */
                M.save(uuid, save);
                return;
            }
            if (status === 1) {
                const ptr = _malloc(32);
                HEAPU8.fill(0, ptr, ptr + 32);
                const loadout = save["loadout"] || [];
                for (let i = 0; i < 24 && i < loadout.length; ++i) HEAPU8[ptr + i] = loadout[i] & 255;
                _restore_save(wsId, parseInt(id.slice(0, 8), 16) >>> 0, parseInt(id.slice(8), 16) >>> 0,
                              (save["score"] || 0) >>> 0, ptr);
                _free(ptr);
            }
            _restore_done(wsId, status);
        };
        M.load = async function(wsId, uuid, plp) {
            let status = 3, saves = [], isDev = false;
            if (M.isGuest(uuid)) {
                let g = M.guests.get(uuid);
                if (!/^guest:[0-9a-f]{48}$/.test(plp) || (g && g.secret !== plp)) status = 4;
                else if (!g && M.guests.size >= 5000) status = 3;
                else {
                    if (!g) { g = { secret: plp, saves: new Map(), ws: wsId, left: Date.now() }; M.guests.set(uuid, g); }
                    g.ws = wsId;
                    g.left = Date.now();
                    status = 1;
                    saves = Array.from(g.saves.values());
                }
            } else try {
                await M.flush(uuid); /* unflushed saves of this account must be visible */
                const r = await M.call("/srv/gardn/load", { "uuid": uuid, "pl_p": plp });
                const st = r[0], j = r[1];
                if (st === 200 && j["ok"]) { status = 1; saves = j["saves"] || []; isDev = j["is_dev"] === true; }
                else if (st === 401 && j["error"] === "expired") status = 2;
                else if (st === 401) status = 4;
                else status = 3; /* 403 = our own secret is wrong, 5xx = master trouble */
            } catch (e) { console.log("master unreachable:", e.message); }
            if (status === 1 && M.readonly && !M.isGuest(uuid)) {
                const o = M.overlay(uuid);
                saves.forEach(function(s) { o.seen.set(String(s["save_id"] || ""), s); });
                saves = saves.filter(function(s) {
                    const id = String(s["save_id"] || "");
                    return !o.remove.has(id) && !o.add.has(id);
                }).concat(Array.from(o.add.values()));
            }
            const ptr = _malloc(32);
            if (status === 1) {
                for (const s of saves) {
                    const id = String(s["save_id"] || "");
                    if (!/^[0-9a-f]{16}$/.test(id)) continue;
                    HEAPU8.fill(0, ptr, ptr + 32);
                    const loadout = s["loadout"] || [];
                    for (let i = 0; i < 24 && i < loadout.length; ++i) HEAPU8[ptr + i] = loadout[i] & 255;
                    _account_save(wsId, parseInt(id.slice(0, 8), 16) >>> 0, parseInt(id.slice(8), 16) >>> 0,
                                  (s["score"] || 0) >>> 0, ptr);
                }
            }
            _free(ptr);
            _account_loaded(wsId, status | (isDev ? 16 : 0));
        };
        /* names that leave this process are quoted so the closure compiler keeps them */
        setInterval(function() { M.flush(); }, 60000).unref();
});
}

void Master::init() {
    master_init_js();
    // the petals the master counts for the "Mythics" leaderboard
    for (PetalID::T id = 0; id < PetalID::kNumPetals; ++id)
        if (PETAL_DATA[id].rarity == RarityID::kMythic)
            EM_ASM({ Module.master.mythic.push($0); }, id);
}

void Master::request_account(int ws_id, std::string const &uuid, std::string const &pl_p) {
    EM_ASM({
        Module.master.load($0, UTF8ToString($1), UTF8ToString($2));
    }, ws_id, uuid.c_str(), pl_p.c_str());
}

void Master::save(std::string const &uuid, PlayerProgress const &progress) {
    EM_ASM({
        const id = ($1 >>> 0).toString(16).padStart(8, "0") + ($2 >>> 0).toString(16).padStart(8, "0");
        Module.master.save(UTF8ToString($0), { "save_id": id, "score": $3 >>> 0, "loadout": Array.from(HEAPU8.subarray($4, $4 + $5)) });
    }, uuid.c_str(), static_cast<uint32_t>(progress.restore_id >> 32), static_cast<uint32_t>(progress.restore_id & 0xffffffffu),
       progress.score, progress.loadout.data(), static_cast<int>(progress.loadout.size()));
}

void Master::request_restore(int ws_id, std::string const &uuid, uint64_t restore_id) {
    EM_ASM({
        const id = ($2 >>> 0).toString(16).padStart(8, "0") + ($3 >>> 0).toString(16).padStart(8, "0");
        Module.master.take($0, UTF8ToString($1), id);
    }, ws_id, uuid.c_str(), static_cast<uint32_t>(restore_id >> 32), static_cast<uint32_t>(restore_id & 0xffffffffu));
}

void Master::add_kill(std::string const &uuid) {
    EM_ASM({ Module.master.entry(UTF8ToString($0)).kills++; }, uuid.c_str());
}

void Master::add_death_score(std::string const &uuid, uint32_t score) {
    EM_ASM({
        const e = Module.master.entry(UTF8ToString($0));
        if ($1 > e.best) e.best = $1;
        e.deaths = Module.master.top3(e.deaths.concat([$1]));
    }, uuid.c_str(), score);
}

void Master::flush() {
    EM_ASM({ Module.master.flush(); });
}

// One request at a time; a list that arrives while the last one is still on its way is skipped
// (the next one is 30 seconds later and says the same). Players are JSON text: {"players": [...]}.
void Master::backup(std::vector<BackupPlayer> const &players) {
    std::string json = "{\"players\":[";
    bool first = true;
    for (BackupPlayer const &p : players) {
        if (p.uuid.find_first_of("\"\\") != std::string::npos) continue;
        // a guest's flower is not kept (the master knows no guests)
        if (p.uuid.rfind("00000000-", 0) == 0) continue;
        if (!first) json += ",";
        first = false;
        json += "{\"uuid\":\"" + p.uuid + "\",\"score\":" + std::to_string(p.score) + ",\"loadout\":[";
        for (size_t i = 0; i < p.loadout.size(); ++i)
            json += (i ? "," : "") + std::to_string(p.loadout[i]);
        json += "]}";
    }
    json += "]}";
    EM_ASM({
        const M = Module.master;
        if (M.readonly || M.backup_busy) return;
        M.backup_busy = true;
        M.call("/srv/gardn/backup", JSON.parse(UTF8ToString($0))).then(function(r) {
            if (r[0] !== 200 && !M.backup_failed) console.log("crash backup refused by the master (" + r[0] + ")");
            M.backup_failed = r[0] !== 200;
        }).catch(function(e) {
            if (!M.backup_failed) console.log("crash backup: master unreachable:", e.message);
            M.backup_failed = true;
        }).finally(function() { M.backup_busy = false; });
    }, json.c_str());
}

WebSocketServer Server::server;
#endif

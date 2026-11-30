// Calibrated short-horizon C++ counterfactual forward model for native SC2 4.10 Terran 5v5.
// Zero mutable global state: all parameters are passed per call.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
constexpr int N = 10;
// type: 0=empty, 1=Marine(48), 2=Marauder(51), 3=Medivac(54)
constexpr double RADIUS[4]   = {0.0, 0.375, 0.5625, 0.75};
constexpr double SPEED[4]    = {0.0, 2.25 / 16.0, 2.25 / 16.0, 2.5 / 16.0};
constexpr double RANGE[4]    = {0.0, 5.0, 6.0, 4.0};
constexpr double COOLDOWN[4] = {0.0, 13.7734, 24.0, 0.0};
constexpr double MAXHP[4]    = {1.0, 45.0, 125.0, 150.0};
constexpr double FIGHTER[4]  = {0.0, 28.0, 60.0, 24.0};
constexpr double HEAL_PER_4  = 2.25;  // Measured median 4.5 HP per 8-loop step = 0.5625 HP/loop

struct Unit {
    double x = 0.0, y = 0.0, hp = 0.0, cd = 0.0, energy = 0.0;
    int type = 0;
    bool alive() const { return type != 0 && hp > 0.0; }
    bool ground() const { return type == 1 || type == 2; }
    bool medivac() const { return type == 3; }
};

using Board = std::array<Unit, N>;
using Plan = std::array<int, 5>;

struct Params {
    int length;        // loops, e.g. 48 or 64
    int moves;         // coordinate descent passes, e.g. 1 or 2
    int search_joint;  // 1 = test team focus-fire plans
    double threshold;  // minimum gain to override incumbent
    double w_hp;       // HP weight (e.g. 0.85)
    double w_shots;    // ready-shot potential weight (e.g. 0.45)
    double w_change;   // per-unit change penalty (e.g. 1.2)
};

inline double dist2d(const Unit &a, const Unit &b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

inline double weapon_gap(const Unit &a, const Unit &b) {
    return dist2d(a, b) - RANGE[a.type] - RADIUS[a.type] - RADIUS[b.type];
}

inline double heal_gap(const Unit &med, const Unit &ally) {
    // Native Medivac beam reach is 4.0 + radii once latched; use 4.0 + 0.5*(r_m+r_a) conservative
    return dist2d(med, ally) - (4.0 + RADIUS[med.type] + RADIUS[ally.type]);
}

inline bool can_attack(const Unit &a, const Unit &b) {
    if (!a.alive() || !b.alive()) return false;
    if (a.type == 1) return true;            // Marine hits ground & air
    if (a.type == 2) return b.ground();      // Marauder hits ground only
    return false;                            // Medivac has no weapon
}

inline double shot_damage(const Unit &a, const Unit &b) {
    if (a.type == 1) return (b.type == 1) ? 6.0 : 5.0;  // Marauder & Medivac have 1 armor
    if (a.type == 2) return (b.type == 2) ? 19.0 : 10.0; // 20-1 vs armored Marauder, 10-0 vs Marine
    return 0.0;
}

inline double unit_dps(const Unit &a, const Unit &b) {
    if (!can_attack(a, b)) return 0.0;
    return shot_damage(a, b) * (16.0 / COOLDOWN[a.type]);
}

inline void approach(Unit &u, const Unit &v, double step) {
    double d = dist2d(u, v);
    if (d > 1e-4) {
        double r = std::min(1.0, step / d);
        u.x += (v.x - u.x) * r;
        u.y += (v.y - u.y) * r;
    }
}

int choose_target(const Board &b, int actor, bool enemy_ai, int sample) {
    const Unit &u = b[actor];
    int other = (actor < 5) ? 5 : 0;
    int best = -1;
    double best_cost = std::numeric_limits<double>::infinity();
    bool any_ground = false;
    for (int j = other; j < other + 5; ++j) {
        if (b[j].alive() && b[j].ground()) { any_ground = true; break; }
    }
    for (int j = other; j < other + 5; ++j) {
        const Unit &v = b[j];
        if (!can_attack(u, v)) continue;
        if (any_ground && v.medivac()) continue;  // Never waste Marine shots on Medivac when ground lives
        double d = dist2d(u, v);
        double cost = d;
        if (!enemy_ai) {
            double g = std::max(0.0, weapon_gap(u, v));
            // Estimate team DPS that can currently hit v
            double team_dps = 0.0;
            for (int k = 0; k < 5; ++k) {
                if (b[k].alive() && can_attack(b[k], v) && weapon_gap(b[k], v) <= 0.6) {
                    team_dps += unit_dps(b[k], v);
                }
            }
            double ttk = v.hp / std::max(5.0, team_dps);
            // Bonus for matching weapon advantage (Marauder->Marauder, Marine->Marine)
            double match_bonus = 0.0;
            if (u.type == 2 && v.type == 2) match_bonus = -1.2;
            if (u.type == 1 && v.type == 1) match_bonus = -0.6;
            cost = 2.6 * g + 0.55 * ttk + 0.08 * d + match_bonus;
            if (sample == 1) cost += 0.4 * g;
        }
        if (cost < best_cost) {
            best_cost = cost;
            best = j;
        }
    }
    return best;
}

int choose_heal_target(const Board &b, int med_idx, const std::array<bool, N> &already_healed) {
    int team = (med_idx < 5) ? 0 : 5;
    const Unit &m = b[med_idx];
    int best = -1;
    double best_score = -1e9;
    for (int j = team; j < team + 5; ++j) {
        const Unit &u = b[j];
        if (!u.alive() || !u.ground() || u.hp >= MAXHP[u.type] - 0.1) continue;
        if (already_healed[j]) continue;
        double d = dist2d(m, u);
        double ratio = u.hp / MAXHP[u.type];
        double in_r = (heal_gap(m, u) <= 0.05) ? 2.5 : 0.0;
        // Strongly prioritize low-HP units in danger of dying, slightly prefer Marauders
        double score = in_r + 3.0 * (1.0 - ratio) + 1.5 * (u.hp < 35.0 ? 1.0 : 0.0)
                       + 0.35 * (u.type == 2 ? 1.0 : 0.0) - 0.35 * d;
        if (score > best_score) {
            best_score = score;
            best = j;
        }
    }
    if (best < 0) {
        // Nobody injured (or all injured already healed): follow nearest ground ally
        double best_d = 1e9;
        for (int j = team; j < team + 5; ++j) {
            if (!b[j].alive() || !b[j].ground()) continue;
            double d = dist2d(m, b[j]);
            if (d < best_d) { best_d = d; best = j; }
        }
    }
    return best;
}

double eval_board(const Board &b, const Params &P) {
    int ally_g = 0, enemy_g = 0;
    for (int i = 0; i < 5; ++i) ally_g += (b[i].alive() && b[i].ground());
    for (int i = 5; i < 10; ++i) enemy_g += (b[i].alive() && b[i].ground());
    if (ally_g == 0 && enemy_g > 0) return -600.0;
    if (enemy_g == 0 && ally_g > 0) return 600.0;
    if (ally_g == 0 && enemy_g == 0) return 0.0;

    double ans = 0.0;
    for (int i = 0; i < N; ++i) {
        const Unit &u = b[i];
        if (!u.alive()) continue;
        int sign = (i < 5) ? 1 : -1;
        if (u.medivac()) {
            // Medivac value scales with remaining friendly ground units
            int own_g = (i < 5) ? ally_g : enemy_g;
            double sc = (own_g > 0) ? (0.12 * u.hp + FIGHTER[3] * std::min(1.5, 0.5 + 0.35 * own_g)) : 0.0;
            ans += sign * sc;
            continue;
        }
        double shots = 0.0;
        int other = (i < 5) ? 5 : 0;
        for (int j = other; j < other + 5; ++j) {
            if (!b[j].alive() || !b[j].ground()) continue;
            double t = std::max(0.0, weapon_gap(u, b[j])) / SPEED[u.type];
            double wait = std::max(t, u.cd);
            double pot = (1.0 - std::min(1.0, wait / 28.0)) * shot_damage(u, b[j]);
            if (pot > shots) shots = pot;
        }
        // Extra penalty for critically low HP ground units near death
        double low_hp_term = 0.14 * std::sqrt(std::max(0.0, u.hp) / MAXHP[u.type]) * MAXHP[u.type];
        double sc = P.w_hp * u.hp + FIGHTER[u.type] + low_hp_term + P.w_shots * shots;
        ans += sign * sc;
    }
    return ans;
}

void separate_ground(Board &b) {
    for (int i = 0; i < N; ++i) {
        if (!b[i].alive() || b[i].medivac()) continue;
        for (int j = i + 1; j < N; ++j) {
            if (!b[j].alive() || b[j].medivac()) continue;
            double dx = b[i].x - b[j].x, dy = b[i].y - b[j].y;
            double push = RADIUS[b[i].type] + RADIUS[b[j].type];
            if (std::abs(dx) >= push || std::abs(dy) >= push) continue;
            double d = std::hypot(dx, dy);
            if (d < 0.005 || d >= push) continue;
            double f = 0.47 * (push - d) / d;
            b[i].x += dx * f; b[i].y += dy * f;
            b[j].x -= dx * f; b[j].y -= dy * f;
        }
    }
    for (int i = 0; i < N; ++i) {
        if (!b[i].alive()) continue;
        double r = RADIUS[b[i].type];
        b[i].x = std::clamp(b[i].x, r, 32.0 - r);
        b[i].y = std::clamp(b[i].y, r, 32.0 - r);
    }
}

double rollout(const Board &initial, const Plan &plan, const int *follows, const Params &P, int sample) {
    Board b = initial;
    int focus[N];
    std::fill_n(focus, N, -1);
    for (int i = 5; i < N; ++i) {
        if (!b[i].alive()) continue;
        if (b[i].ground()) {
            focus[i] = (sample == 0 && follows[i - 5] >= 0 && b[follows[i - 5]].alive())
                           ? follows[i - 5]
                           : choose_target(b, i, true, sample);
            b[i].cd = (sample == 0) ? 2.0 : COOLDOWN[b[i].type] * 0.55;
        }
    }

    double mid = 0.0;
    for (int loop = 0; loop < P.length; loop += 4) {
        Board next = b;
        double hp_delta[N] = {};
        std::array<bool, N> healed = {};

        // Process Medivacs first to reserve exclusive heal targets (SC2 AlreadyTargeted rule)
        for (int i = 0; i < N; ++i) {
            const Unit &u = b[i];
            if (!u.alive() || !u.medivac()) continue;
            Unit &v = next[i];
            int action = (i < 5 && loop < 8) ? plan[i] : -1;
            if (action >= 2 && action <= 5) {
                double delta = 4.0 * SPEED[3];
                v.x += delta * ((action == 4) - (action == 5));
                v.y += delta * ((action == 2) - (action == 3));
                continue;
            }
            int tgt = -1;
            if (i < 5 && action >= 6) {
                int cand = action - 6;  // Medivac action 6+j heals ally u{j}
                if (cand >= 0 && cand < 5 && b[cand].alive() && b[cand].ground()) tgt = cand;
            }
            if (tgt < 0) {
                tgt = choose_heal_target(b, i, healed);
            }
            if (tgt < 0) continue;
            const Unit &pat = b[tgt];
            double g = heal_gap(u, pat);
            if (g <= 0.05) {
                if (pat.hp < MAXHP[pat.type] - 0.05 && !healed[tgt] && u.energy > 0.5) {
                    double amt = std::min(HEAL_PER_4, MAXHP[pat.type] - pat.hp);
                    hp_delta[tgt] += amt;
                    v.energy = std::max(0.0, u.energy - amt / 3.0);
                    healed[tgt] = true;
                }
            } else if (action != 1) {
                approach(v, pat, std::min(g, 4.0 * SPEED[3]));
            }
        }

        // Process ground units (Marines & Marauders)
        for (int i = 0; i < N; ++i) {
            const Unit &u = b[i];
            if (!u.alive() || !u.ground()) continue;
            Unit &v = next[i];
            v.cd = std::max(0.0, u.cd - 4.0);
            int action = (i < 5 && loop < 8) ? plan[i] : -1;

            if (action >= 2 && action <= 5) {
                double delta = 4.0 * SPEED[u.type];
                v.x += delta * ((action == 4) - (action == 5));
                v.y += delta * ((action == 2) - (action == 3));
                continue;
            }

            if (i < 5 && action >= 6) {
                focus[i] = 5 + (action - 6);
            } else if (i < 5 && (focus[i] < 0 || loop % 8 == 0 || !b[focus[i]].alive())) {
                focus[i] = choose_target(b, i, false, sample);
            }
            if (focus[i] < 0 || !b[focus[i]].alive()) {
                focus[i] = choose_target(b, i, i >= 5, sample);
            }

            int j = focus[i];
            if (action == 1) {
                // STOP: do not move; auto-fire at nearest compatible enemy in native weapon reach
                int other = (i < 5) ? 5 : 0;
                int best_j = -1;
                double best_d = 1e9;
                for (int k = other; k < other + 5; ++k) {
                    if (!can_attack(u, b[k])) continue;
                    if (weapon_gap(u, b[k]) <= 0.03) {
                        double d = dist2d(u, b[k]);
                        if (d < best_d) { best_d = d; best_j = k; }
                    }
                }
                if (best_j < 0) continue;
                j = best_j;
            }
            if (j < 0 || !can_attack(u, b[j])) continue;
            const Unit &victim = b[j];
            double g = weapon_gap(u, victim);
            if (g > 0.03) {
                if (action != 1) approach(v, victim, std::min(g, 4.0 * SPEED[u.type]));
            } else if (v.cd <= 0.0) {
                hp_delta[j] -= shot_damage(u, victim);
                v.cd = COOLDOWN[u.type];
            }
        }

        for (int i = 0; i < N; ++i) {
            if (!next[i].alive()) continue;
            next[i].hp = std::clamp(next[i].hp + hp_delta[i], 0.0, MAXHP[next[i].type]);
        }
        separate_ground(next);
        b = next;
        if (loop == 12) mid = eval_board(b, P);
    }
    return 0.72 * eval_board(b, P) + 0.28 * mid;
}
}  // namespace

extern "C" void select_terran(
    const double *raw,      // 10 * 6: x, y, hp, cd, energy, type (1=Mar,2=Mrd,3=Med)
    const int *mask,        // 5 * 11: legal SMAC action mask
    const int *orig,        // 5: incumbent action plan
    const int *follows,     // 5: estimated ally target index (0..4) per enemy, or -1
    int length,
    int moves,
    int search_joint,
    double threshold,
    double w_hp,
    double w_shots,
    double w_change,
    int *orders,            // out: 5
    double *gain_out        // out: 1
) {
    Board b;
    for (int i = 0; i < N; ++i) {
        const double *d = raw + 6 * i;
        b[i] = {d[0], d[1], d[2], d[3], d[4], static_cast<int>(d[5])};
    }
    Plan initial;
    std::copy_n(orig, 5, initial.begin());
    Params P{length, moves, search_joint, threshold, w_hp, w_shots, w_change};

    auto score_plan = [&](const Plan &pl) {
        return 0.5 * (rollout(b, pl, follows, P, 0) + rollout(b, pl, follows, P, 1));
    };

    double base = score_plan(initial);
    Plan best_plan = initial;
    double best_score = base;

    // 1. Test coordinated team focus-fire on each visible ground enemy
    if (P.search_joint) {
        for (int ej = 5; ej < 10; ++ej) {
            if (!b[ej].alive() || !b[ej].ground()) continue;
            int cmd = 6 + (ej - 5);
            // Variant A: all ready/attacking ground units that can legally attack ej focus ej
            Plan joint = initial;
            int changed = 0;
            for (int i = 0; i < 5; ++i) {
                if (!b[i].alive() || !b[i].ground()) continue;
                if (!mask[i * 11 + cmd]) continue;
                if (weapon_gap(b[i], b[ej]) <= 0.25) {
                    if (joint[i] != cmd) { joint[i] = cmd; changed++; }
                }
            }
            if (changed > 0) {
                double sc = score_plan(joint) - P.w_change * changed;
                if (sc > best_score) { best_score = sc; best_plan = joint; }
            }
            // Variant B: only non-retreating ground units focus ej (preserves active retreats)
            Plan joint_keep = initial;
            int changed_k = 0;
            for (int i = 0; i < 5; ++i) {
                if (!b[i].alive() || !b[i].ground()) continue;
                if (initial[i] >= 2 && initial[i] <= 5) continue;
                if (!mask[i * 11 + cmd]) continue;
                if (weapon_gap(b[i], b[ej]) <= 0.25) {
                    if (joint_keep[i] != cmd) { joint_keep[i] = cmd; changed_k++; }
                }
            }
            if (changed_k > 0 && joint_keep != joint) {
                double sc = score_plan(joint_keep) - P.w_change * changed_k;
                if (sc > best_score) { best_score = sc; best_plan = joint_keep; }
            }
        }
    }

    // 2. Coordinate descent passes (1-unit or 2-unit refinement from initial and from best_plan)
    auto refine = [&](Plan start_plan, double start_raw_score) {
        Plan cur = start_plan;
        double cur_sc = start_raw_score;
        for (int pass = 0; pass < P.moves; ++pass) {
            int best_i = -1, best_a = -1;
            double pass_best = cur_sc;
            for (int i = 0; i < 5; ++i) {
                if (!b[i].alive()) continue;
                int orig_a = cur[i];
                for (int a = 1; a < 11; ++a) {
                    if (a == orig_a || !mask[i * 11 + a]) continue;
                    // Do not let a Marine waste shots on an enemy Medivac while ground enemies live
                    if (b[i].type == 1 && a >= 6 && b[5 + a - 6].medivac()) continue;
                    cur[i] = a;
                    int diff = 0;
                    for (int k = 0; k < 5; ++k) diff += (cur[k] != initial[k]);
                    double sc = score_plan(cur) - P.w_change * diff;
                    if (sc > pass_best) {
                        pass_best = sc;
                        best_i = i;
                        best_a = a;
                    }
                }
                cur[i] = orig_a;
            }
            if (best_i < 0) break;
            cur[best_i] = best_a;
            cur_sc = pass_best;
            if (cur_sc > best_score) {
                best_score = cur_sc;
                best_plan = cur;
            }
        }
    };

    refine(initial, base);
    if (best_plan != initial && P.moves >= 1) {
        refine(best_plan, best_score);
    }

    if (best_score < base + P.threshold) {
        best_plan = initial;
        best_score = base;
    }
    std::copy_n(best_plan.begin(), 5, orders);
    *gain_out = best_score - base;
}

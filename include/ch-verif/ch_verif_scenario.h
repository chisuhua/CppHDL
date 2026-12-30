// include/ch-verif/ch_verif_scenario.h
//
// 场景机制 + 记分板（ADR-104 · design.md §2.7 / §2.8）。
//
// ── 记分板（V5/V7/B-8）────────────────────────────────────────────────────
//   · 按 **（BFM 实例 × 方向）各一条 FIFO**，按 canonical 顺序匹配；
//   · `id` 只作**逐笔断言**，绝不作配对键（`wr_beat` 无 id · 多拍 `rd_beat`
//     共享 id · cache 下游 id 恒 0）；
//   · 写数据拍（无 id）按「所属写上下文 + 已握手拍计数」配对。
//
// ── 场景（V13）────────────────────────────────────────────────────────────
//   · 步骤类型：`Read` / `Write` / `Expect` / `InjectErrorRule` / `ReadyScript`；
//   · 顺序执行、失败即停；失败异常消息含 **步骤号 + 端口名 + 描述**；
//   · 并发 / 多主用例直接用 `Scheduler` + 句柄 API（不受顺序 DSL 限制）。
#pragma once

#include "ch-verif/ch_verif_mem_mapped.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ch::ch_verif {

// ── 记分板（期望 = 手推字面量 / 预装载图案 / 协议不变量；禁从仿真输出生成）──
class Scoreboard {
public:
    struct ReadExpectation {
        std::uint64_t id = 0;
        std::vector<std::uint64_t> beats;
        std::uint64_t resp = 0;
    };
    struct WriteExpectation {
        std::uint64_t id = 0;
        std::vector<MemMappedWrBeatSpec> beats;
        std::uint64_t resp = 0;
    };

    void expect_read(const void *bfm, ReadExpectation e) {
        read_q_[bfm].push_back(std::move(e));
    }
    void expect_write(const void *bfm, WriteExpectation e) {
        write_q_[bfm].push_back(std::move(e));
    }

    /// 观测一笔读（逐拍数据 + 聚合 resp + 逐笔 id 断言）；顺序不符 ⇒ `protocol_error`
    void observe_read(const void *bfm, const MemMappedReadResult &actual) {
        auto it = read_q_.find(bfm);
        if (it == read_q_.end() || it->second.empty()) {
            throw protocol_error(
                "ch-verif-scoreboard-unexpected: "
                "MemMappedScoreboard.rd_beat | read | expected=<none> actual=id " +
                std::to_string(actual.resp.id));
        }
        const ReadExpectation exp = it->second.front();
        const std::string prefix =
            "ch-verif-scoreboard-read: MemMappedScoreboard.rd_beat | read | ";
        if (actual.resp.id != exp.id) {
            throw protocol_error(prefix + "id-echo | expected=" + std::to_string(exp.id) +
                                 " actual=" + std::to_string(actual.resp.id));
        }
        if (actual.beats.size() != exp.beats.size()) {
            throw protocol_error(prefix + "beat-count | expected=" +
                                 std::to_string(exp.beats.size()) + " actual=" +
                                 std::to_string(actual.beats.size()));
        }
        for (std::size_t i = 0; i < exp.beats.size(); ++i) {
            if (actual.beats[i] != exp.beats[i]) {
                throw protocol_error(prefix + "beat[" + std::to_string(i) + "] | expected=" +
                                     detail::hex_u64(exp.beats[i]) + " actual=" +
                                     detail::hex_u64(actual.beats[i]));
            }
        }
        if (actual.resp.resp != exp.resp) {
            throw protocol_error(prefix + "resp | expected=" + std::to_string(exp.resp) +
                                 " actual=" + std::to_string(actual.resp.resp));
        }
        it->second.pop_front();
        ++read_observed_[bfm];
    }

    /// 写数据拍：按所属写上下文 + 已握手拍计数配对（**不使用 id**）
    void observe_write_beat(const void *bfm, std::uint64_t data, std::uint8_t wstrb, bool last) {
        auto it = write_q_.find(bfm);
        const std::size_t idx = write_beat_count_[bfm];
        if (it == write_q_.end() || it->second.empty() || idx >= it->second.front().beats.size()) {
            throw protocol_error(
                "ch-verif-scoreboard-unexpected: "
                "MemMappedScoreboard.wr_beat | write-beat | expected=<in-context> actual=extra "
                "beat idx=" +
                std::to_string(idx));
        }
        const MemMappedWrBeatSpec &exp = it->second.front().beats[idx];
        const std::string prefix = "ch-verif-scoreboard-write: MemMappedScoreboard.wr_beat | write "
                                   "beat[" + std::to_string(idx) + "] | ";
        if (data != exp.data || wstrb != exp.wstrb || last != exp.last) {
            throw protocol_error(prefix + "expected=data " + detail::hex_u64(exp.data) +
                                 " wstrb=" + std::to_string(exp.wstrb) +
                                 " last=" + std::to_string(exp.last ? 1 : 0) +
                                 " actual=data " + detail::hex_u64(data) +
                                 " wstrb=" + std::to_string(wstrb) +
                                 " last=" + std::to_string(last ? 1 : 0));
        }
        write_beat_count_[bfm] = idx + 1;
    }

    /// 写应答：配对当前写上下文（id 逐笔断言）
    void observe_write_resp(const void *bfm, const MemMappedResp &actual) {
        auto it = write_q_.find(bfm);
        if (it == write_q_.end() || it->second.empty()) {
            throw protocol_error(
                "ch-verif-scoreboard-unexpected: "
                "MemMappedScoreboard.wr_resp | write-resp | expected=<none> actual=id " +
                std::to_string(actual.id));
        }
        const WriteExpectation exp = it->second.front();
        const std::string prefix =
            "ch-verif-scoreboard-write: MemMappedScoreboard.wr_resp | write | ";
        const std::size_t seen = write_beat_count_[bfm];
        if (seen != exp.beats.size()) {
            throw protocol_error(prefix + "beat-count | expected=" +
                                 std::to_string(exp.beats.size()) + " actual=" +
                                 std::to_string(seen));
        }
        if (actual.id != exp.id) {
            throw protocol_error(prefix + "id-echo | expected=" + std::to_string(exp.id) +
                                 " actual=" + std::to_string(actual.id));
        }
        if (actual.resp != exp.resp) {
            throw protocol_error(prefix + "resp | expected=" + std::to_string(exp.resp) +
                                 " actual=" + std::to_string(actual.resp));
        }
        it->second.pop_front();
        write_beat_count_[bfm] = 0;
        ++write_observed_[bfm];
    }

    /// 便利：一次写事务的 beat 序列 + 应答（按顺序喂给上面两个核对函数）
    void observe_write(const void *bfm, const std::vector<MemMappedWrBeatSpec> &beats,
                       const MemMappedResp &resp) {
        for (const auto &b : beats) observe_write_beat(bfm, b.data, b.wstrb, b.last);
        observe_write_resp(bfm, resp);
    }

    std::size_t pending_read(const void *bfm) const {
        auto it = read_q_.find(bfm);
        return it == read_q_.end() ? 0 : it->second.size();
    }
    std::size_t pending_write(const void *bfm) const {
        auto it = write_q_.find(bfm);
        return it == write_q_.end() ? 0 : it->second.size();
    }
    std::size_t observed_reads(const void *bfm) const {
        auto it = read_observed_.find(bfm);
        return it == read_observed_.end() ? 0 : it->second;
    }
    std::size_t observed_writes(const void *bfm) const {
        auto it = write_observed_.find(bfm);
        return it == write_observed_.end() ? 0 : it->second;
    }

private:
    std::map<const void *, std::deque<ReadExpectation>> read_q_;
    std::map<const void *, std::deque<WriteExpectation>> write_q_;
    std::map<const void *, std::size_t> write_beat_count_;
    std::map<const void *, std::size_t> read_observed_;
    std::map<const void *, std::size_t> write_observed_;
};

// ── 场景机制（机制入库 · 业务语料落测试侧）────────────────────────────────
struct ScenarioStep {
    enum class Kind { Read, Write, Expect, InjectErrorRule, ReadyScript };
    Kind kind = Kind::Expect;
    std::string port;
    std::string description;
    std::function<void()> action;

    static const char *kind_name(Kind k) {
        switch (k) {
        case Kind::Read: return "read";
        case Kind::Write: return "write";
        case Kind::Expect: return "expect";
        case Kind::InjectErrorRule: return "inject-error-rule";
        case Kind::ReadyScript: return "ready-script";
        }
        return "unknown";
    }
    static ScenarioStep make(Kind k, std::string port, std::string description,
                             std::function<void()> action) {
        ScenarioStep s;
        s.kind = k;
        s.port = std::move(port);
        s.description = std::move(description);
        s.action = std::move(action);
        return s;
    }
    static ScenarioStep read(std::string port, std::string description,
                             std::function<void()> action) {
        return make(Kind::Read, std::move(port), std::move(description), std::move(action));
    }
    static ScenarioStep write(std::string port, std::string description,
                              std::function<void()> action) {
        return make(Kind::Write, std::move(port), std::move(description), std::move(action));
    }
    static ScenarioStep expect(std::string port, std::string description,
                               std::function<void()> action) {
        return make(Kind::Expect, std::move(port), std::move(description), std::move(action));
    }
    static ScenarioStep inject_error_rule(std::string port, std::string description,
                                          std::function<void()> action) {
        return make(Kind::InjectErrorRule, std::move(port), std::move(description),
                    std::move(action));
    }
    static ScenarioStep ready_script(std::string port, std::string description,
                                     std::function<void()> action) {
        return make(Kind::ReadyScript, std::move(port), std::move(description),
                    std::move(action));
    }
};

class Scenario {
public:
    void add(ScenarioStep step) { steps_.push_back(std::move(step)); }
    const std::vector<ScenarioStep> &steps() const { return steps_; }

    /// 顺序执行；失败即停，异常消息带步骤号 + 端口名 + 描述（保持异常类型）
    void run(MemMappedScheduler &sched) {
        (void)sched;
        for (std::size_t i = 0; i < steps_.size(); ++i) {
            const auto &step = steps_[i];
            if (!step.action) {
                throw protocol_error("ch-verif-scenario-no-action: scenario step " +
                                     std::to_string(i + 1) + " (kind=" +
                                     ScenarioStep::kind_name(step.kind) + ", port=" + step.port +
                                     ") | empty action");
            }
            const std::string prefix = "ch-verif-scenario: scenario step " +
                                       std::to_string(i + 1) + " (kind=" +
                                       ScenarioStep::kind_name(step.kind) + ", port=" +
                                       step.port + ", " + step.description + ")";
            try {
                step.action();
            } catch (const timeout_error &e) {
                throw timeout_error(prefix + " | " + e.what());
            } catch (const reset_abort_error &e) {
                throw reset_abort_error(prefix + " | " + e.what());
            } catch (const protocol_error &e) {
                throw protocol_error(prefix + " | " + e.what());
            } catch (const binding_error &e) {
                throw binding_error(prefix + " | " + e.what());
            } catch (const MemMappedError &e) {
                throw protocol_error(prefix + " | " + e.what());
            } catch (const std::exception &e) {
                throw protocol_error(prefix + " | " + e.what());
            }
        }
    }

private:
    std::vector<ScenarioStep> steps_;
};

} // namespace ch::ch_verif

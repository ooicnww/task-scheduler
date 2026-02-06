#pragma once

#include <memory>
#include <map>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>


template<bool B, typename T = void>
struct my_enable_if {};

template<typename T>
struct my_enable_if<true, T> {
    using type = T;
};

template<typename T>
struct is_pointer {
    static const bool value = false;
};

template<typename T>
struct is_pointer<T*> {
    static const bool value = true;
};

class TTaskScheduler;

class TaskID {
    std::size_t id_{};
public:
    explicit TaskID(std::size_t id = 0)
        : id_{id} {}
    bool operator<(const TaskID &o) const {
        return id_ < o.id_;
    }
    size_t get() const {
        return id_;
    }
};

template<typename T> class FutureResult;

template<typename T>
struct my_unwrap_future {
    using type = T;
};

template<typename T>
struct my_unwrap_future<FutureResult<T>> {
    using type = T;
};

template<typename T>
class FutureResult {
    TaskID id_{};
public:
    explicit FutureResult(TaskID id)
        : id_{id} {}
    TaskID getID() const {
        return id_;
    }
};

template<typename T>
class Arg {
    bool now_{true};
    T value_{};
    TaskID future_{};
public:
    explicit Arg(const T &v)
        : now_{true}, value_{v} {}
    explicit Arg(const FutureResult<T> &f)
        : now_{false}, future_{f.getID()} {}

    bool isNow() const {
        return now_;
    }
    TaskID getFutureId() const {
        return future_;
    }

    T resolve(TTaskScheduler &sched) const;
};

class VHolder {
public:
    virtual ~VHolder() = default;
};

template<typename T>
class Holder : public VHolder {
public:
    T value;
    explicit Holder(const T &v)
        : value{v} {}
};

class VTask {
public:
    virtual void execute() = 0; virtual ~VTask() = default;
};


template<typename Callable>
class Task0 : public VTask {
    Callable func_;
    TTaskScheduler *sched_{};
    TaskID id_{};
public:
    Task0(Callable f, TTaskScheduler *s, TaskID id)
        : func_{f}, sched_{s}, id_{id} {}
    void execute() override {
        sched_->storeResult(id_, func_());
    }
};

template<typename R, typename A1>
class Task1 : public VTask {
    R (*func_)(A1) = nullptr;
    Arg<typename my_unwrap_future<A1>::type> arg1_;
    TTaskScheduler *sched_{};
    TaskID id_{};
public:
    Task1(R (*f)(A1), const Arg<typename my_unwrap_future<A1>::type> &a1, TTaskScheduler *s, TaskID id)
        : func_{f}, arg1_{a1}, sched_{s}, id_{id} {}
    void execute() override {
        sched_->storeResult(id_, func_(arg1_.resolve(*sched_)));
    }
};

template<typename Func, typename A1, typename A2, typename R>
class Task2 : public VTask {
    Func func_;
    Arg<typename my_unwrap_future<A1>::type> a1_;
    Arg<typename my_unwrap_future<A2>::type> a2_;
    TTaskScheduler *sched_{};
    TaskID id_{};
public:
    Task2(Func f, const Arg<typename my_unwrap_future<A1>::type> &arg1, const Arg<typename my_unwrap_future<A2>::type> &arg2, TTaskScheduler *s, TaskID id)
        : func_{f}, a1_{arg1}, a2_{arg2}, sched_{s}, id_{id} {}
    void execute() override {
        sched_->storeResult(id_, func_(a1_.resolve(*sched_), a2_.resolve(*sched_)));
    }
};

struct Node {
    std::unique_ptr<VTask> task;
    std::unique_ptr<VHolder> result;
    std::vector<TaskID> deps;
    bool done = false;
};

class TTaskScheduler {
    std::map<TaskID, Node> g_;
    std::size_t next_id_ = 0;
    TaskID genID() {
        return TaskID(next_id_++);
    }
public:
    template<typename T>
    void storeResult(TaskID id, const T &value) {
        g_[id].result.reset(new Holder<T>(value));
    }

    template<typename R>
    TaskID add(R (*func)()) {
        TaskID id = genID();
        g_[id].task.reset(new Task0<R (*)()>(func, this, id));
        g_[id].result = nullptr;
        return id;
    }

    template<typename Callable, typename = typename my_enable_if<!is_pointer<Callable>::value>::type>
    TaskID add(Callable func) {
        TaskID id = genID();
        g_[id].task.reset(new Task0<Callable>(func, this, id));
        g_[id].result = nullptr;
        return id;
    }

    template<typename R, typename A1>
    TaskID add(R (*func)(A1), const A1 &a1_raw) {
        using T1 = typename my_unwrap_future<A1>::type;
        Arg<T1> a1(a1_raw);
        TaskID id = genID();
        g_[id].task.reset(new Task1<R, A1>(func, a1, this, id));
        g_[id].result = nullptr;
        if (!a1.isNow()) g_[id].deps.push_back(a1.getFutureId());
        return id;
    }

    template<typename Func, typename A1, typename A2>
    TaskID add(Func func, A1 a1_raw, A2 a2_raw) {
        using T1 = typename my_unwrap_future<A1>::type;
        using T2 = typename my_unwrap_future<A2>::type;
        using R  = decltype(func(*((T1 *)nullptr), *((T2 *)nullptr)));

        Arg<T1> a1(a1_raw);
        Arg<T2> a2(a2_raw);
        TaskID id = genID();
        g_[id].task.reset(new Task2<Func, A1, A2, R>(func, a1, a2, this, id));
        g_[id].result = nullptr;
        if (!a1.isNow()) g_[id].deps.push_back(a1.getFutureId());
        if (!a2.isNow()) g_[id].deps.push_back(a2.getFutureId());
        return id;
    }

    template<typename Class, typename Ret, typename ArgT, typename Obj, typename ArgRaw>
    TaskID add(Ret (Class::*method)(ArgT) const, Obj obj_raw, ArgRaw arg_raw) {
        auto lambda = [method](Class obj, ArgT arg) {
            return (obj.*method)(arg);
        };
        return add(lambda, obj_raw, arg_raw);
    }

    template<typename T> FutureResult<T> getFutureResult(TaskID id) {
        return FutureResult<T>(id);
    }

    template<typename T>
    T getResult(TaskID id) {
        Node &n = g_[id];
        if (!n.done) {
            for (TaskID d : n.deps) executeTask(d);
            n.task->execute();
            n.done = true;
        }
        return static_cast<Holder<T> *>(n.result.get())->value;
    }

    void executeAll() {
        for (auto &[id, _] : g_) {
            executeTask(id);
        }
    }

private:
    void executeTask(TaskID id) {
        Node &n = g_[id];
        if (n.done) return;
        for (TaskID d : n.deps) executeTask(d);
        n.task->execute();
        n.done = true;
    }
public:
    void dumpDot(const char* dotFile = "graph.dot", const char* pngFile  = "graph.png", bool makePng = true){
        FILE* fp = std::fopen(dotFile, "w");
        if (!fp) {
            std::fprintf(stderr,"dumpDot: cannot open %s\n",dotFile); return;
        }

        std::fprintf(fp, "digraph TaskGraph {\n""  rankdir = LR;\n""  node [shape=box, style=rounded, fontname=\"Consolas\"];\n");

        for (const auto& p : g_) {
            std::size_t id     = p.first.get();
            std::size_t shown  = id + 1;
            const char* kind =
                p.second.deps.empty() ? "Source" :
                p.second.done          ? "Done"   : "Task";

            std::fprintf(fp, "  n%zu [label=\"Task %zu\\n%s\"];\n", shown, shown, kind);

            for (TaskID d : p.second.deps) {
                std::size_t depShown = d.get() + 1;
                std::fprintf(fp, "  n%zu -> n%zu;\n", shown, depShown);
            }
        }
        std::fprintf(fp, "}\n");
        std::fclose(fp);
        std::printf("DOT-graph saved to \"%s\" (%zu nodes)\n", dotFile, g_.size());

        #ifdef _WIN32
        std::string cmd = "dot -Tpng \"" + std::string(dotFile) + "\" -o \""   + std::string(pngFile) + "\"";
        #else std::string cmd = "dot -Tpng " + std::string(dotFile) +" -o "       + std::string(pngFile);
        #endif
        if (makePng && std::system(cmd.c_str()) == 0)
            std::printf("PNG-файл создан: %s\n", pngFile);
    }
};



template<typename T>
T Arg<T>::resolve(TTaskScheduler &sched) const {
    return now_ ? value_ : sched.getResult<T>(future_);
}

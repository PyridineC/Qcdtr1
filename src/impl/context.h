/**
* @file context.h
*
*
*/
#pragma once

#include <qcd_enum.h>

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>

#include <cppsim/circuit.hpp>
#include <cppsim/state.hpp>
#include <cppsim/observable.hpp>





struct QcdContext {
	using ResourceID = unsigned int;
	using CircFlag = uint32_t;

	unsigned int CircuitWidth{ 0 };
	std::map<ResourceID, std::unique_ptr<QuantumCircuit>> Segments{};
	std::pair<ResourceID, std::unique_ptr<QuantumCircuit>> Editing{};
	CircFlag EditFlag{ 0 };
	std::unique_ptr<QuantumState> KetBuffer{};
	std::map<ResourceID, std::unique_ptr<Observable>> Observables{};
};


class ContextManager {
public:
	using ContextKey = std::thread::id;


	ContextManager(const ContextManager&) = delete;
	ContextManager& operator=(const ContextManager&) = delete;

	static ContextManager& getInstance() {
		static ContextManager* instance = new ContextManager();
		return *instance;
	}

	void createContext() {
		const ContextKey context_id = std::this_thread::get_id();
		std::unique_lock lock(mContextMutex);
		mContexts.insert_or_assign(
			context_id,
			std::make_shared<QcdContext>()
		);
	}

	std::shared_ptr<QcdContext> getContext() {
		const ContextKey context_id = std::this_thread::get_id();
		std::shared_lock lock(mContextMutex);
		if (auto iter = mContexts.find(context_id); iter != mContexts.end()) {
			return std::shared_ptr<QcdContext>(iter->second);
		}
		return std::shared_ptr<QcdContext>(nullptr);
	}

	void deleteContext() {
		const ContextKey context_id = std::this_thread::get_id();
		std::unique_lock lock(mContextMutex);
		mContexts.erase(context_id);
	}

private:
	ContextManager() = default;

	std::map<ContextKey, std::shared_ptr<QcdContext>> mContexts;
	std::shared_mutex mContextMutex;

};


class ThreadContextGuard {
private:
	ThreadContextGuard() {
		ContextManager::getInstance().createContext();
	}

public:

	ThreadContextGuard(const ThreadContextGuard&) = delete;
	ThreadContextGuard& operator=(const ThreadContextGuard&) = delete;

	static ThreadContextGuard& getInstance() {
		thread_local ThreadContextGuard instance;
		return instance;
	}

	~ThreadContextGuard() {
		ContextManager::getInstance().deleteContext();
	}

	std::shared_ptr<QcdContext> getContext() {
		return ContextManager::getInstance().getContext();
	}

	unsigned int newResourceID() {
		return ++mResourceCount;
	}

	int ErrorCode{ QCD_NO_ERROR };

private:
	unsigned int mResourceCount{ 0 };

};






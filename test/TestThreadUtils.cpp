#include <utils/ThreadUtils.h>

#include <QCoreApplication>
#include <QTimer>

#include <atomic>
#include <iostream>

class TestWorker : public QObject
{
	Q_OBJECT

public:
	TestWorker(std::atomic<bool>& destroyedInThread, std::atomic<bool>& deferredDeleted, int delay)
		: _destroyedInThread(destroyedInThread)
		, _deferredDeleted(deferredDeleted)
		, _delay(delay)
	{
	}

	~TestWorker() override
	{
		_destroyedInThread.store(QThread::currentThread() == thread());
		auto* deferred = new QObject();
		QObject::connect(deferred, &QObject::destroyed, [&flag = _deferredDeleted]() { flag.store(true); });
		deferred->deleteLater();
	}

	void stop()
	{
		QTimer::singleShot(_delay, this, &TestWorker::stopped);
	}

signals:
	void stopped();

private:
	std::atomic<bool>& _destroyedInThread;
	std::atomic<bool>& _deferredDeleted;
	int _delay;
};

int main(int argc, char** argv)
{
	QCoreApplication app(argc, argv);
	std::atomic<bool> destroyedInThread{false};
	std::atomic<bool> deferredDeleted{false};
	QThread thread;
	QPointer<TestWorker> worker = new TestWorker(destroyedInThread, deferredDeleted, 50);
	worker->moveToThread(&thread);
	thread.start();

	std::cout << "1. Requesting shutdown with a 1 ms timeout (worker delay: 50 ms)." << std::endl;
	std::cout << "   A timeout warning is expected." << std::endl;
	const bool first = safeShutdownThreadAndDeleteWorker(worker, &thread, &TestWorker::stopped, &TestWorker::stop, 1);
	std::cout << "2. Retrying shutdown with a 5000 ms timeout." << std::endl;
	const bool second = safeShutdownThreadAndDeleteWorker(worker, &thread, &TestWorker::stopped, &TestWorker::stop, 5000);
	std::cout << "3. Repeating shutdown after the worker has stopped." << std::endl;
	const bool repeated = safeShutdownThreadAndDeleteWorker(worker, &thread, &TestWorker::stopped, &TestWorker::stop, 5000);

	bool passed = true;
	auto check = [&passed](const char* description, bool condition)
	{
		std::cout << (condition ? "PASS: " : "FAIL: ") << description << '\n';
		passed = passed && condition;
	};
	check("First shutdown timed out", !first);
	check("Shutdown retry succeeded", second);
	check("Repeated shutdown succeeded", repeated);
	check("Worker was deleted", worker.isNull());
	check("Thread stopped", !thread.isRunning());
	check("Worker was destroyed in its own thread", destroyedInThread.load());
	check("Deferred cleanup completed", deferredDeleted.load());
	std::cout << (passed ? "Thread utility test passed." : "Thread utility test failed.") << std::endl;
	return passed ? 0 : 1;
}

#include "TestThreadUtils.moc"

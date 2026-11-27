// The OpenBlood COM service. It carries the engine's JSON service protocol for the Windows app
// as an out-of-process COM server, which Windows starts when a client creates the
// OpenBloodService class. See the README for registration and the client side.
#include <backtrace/errors/formatter.hpp>
#include <CLI/CLI.hpp>
#include <fmt/format.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <OpenBloodService_h.h>

import std;
import foundation;
import ob;

namespace ob::com {
namespace {

using namespace std::chrono_literals;

// Without clients for this long the service exits, and COM starts it again on demand.
constexpr auto kIdleExit = 60s;
// The OLE Automation marshaler, which marshals the interface from its type library.
constexpr GUID kUniversalMarshaler{0x00020424, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

void check(const HRESULT result, const std::string_view operation) {
  if (FAILED(result)) {
    throw ServiceTransportError("{} failed with 0x{:08x}.", operation, static_cast<u32>(result));
  }
}

[[nodiscard]] std::string toUtf8(const std::wstring_view text) {
  if (text.empty()) {
    return {};
  }
  const auto size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
  std::string result(static_cast<usize>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
  return result;
}

[[nodiscard]] std::wstring toUtf16(const std::string_view text) {
  if (text.empty()) {
    return {};
  }
  const auto size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring result(static_cast<usize>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
  return result;
}

[[nodiscard]] std::wstring guidText(const GUID& guid) {
  std::array<wchar_t, 64> text{};
  StringFromGUID2(guid, text.data(), static_cast<int>(text.size()));
  return text.data();
}

[[nodiscard]] fs::path executablePath() {
  std::wstring path(MAX_PATH, L'\0');
  while (true) {
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size < path.size()) {
      path.resize(size);
      return path;
    }
    path.resize(path.size() * 2);
  }
}

// Runs requests one at a time on the thread that owns HID, as handleServiceRequest asks. COM
// delivers calls on its own threads, which wait here for their answer.
class Worker {
public:
  Worker() : thread_([this](const std::stop_token& stop) { run(stop); }) {}

  [[nodiscard]] std::string call(std::string request) {
    std::packaged_task<std::string()> task([this, request = std::move(request)] {
      return handleServiceRequest(request, {.cancelled = [this] { return stopping_.load(); }, .inputAccessGranted = {}});
    });
    auto answer = task.get_future();
    {
      const std::scoped_lock lock(mutex_);
      queue_.push_back(std::move(task));
    }
    ready_.notify_one();
    return answer.get();
  }

  void stop() {
    stopping_ = true;
    thread_.request_stop();
  }

private:
  void run(const std::stop_token& stop) {
    while (true) {
      std::packaged_task<std::string()> task;
      {
        std::unique_lock lock(mutex_);
        if (!ready_.wait(lock, stop, [this] { return !queue_.empty(); })) {
          return;
        }
        task = std::move(queue_.front());
        queue_.pop_front();
      }
      task();
    }
  }

  std::mutex mutex_;
  std::condition_variable_any ready_;
  std::deque<std::packaged_task<std::string()>> queue_;
  std::atomic<bool> stopping_{false};
  std::jthread thread_;
};

// Counts the service objects that clients hold. The process exits after none were held for
// kIdleExit.
class Lifetime {
public:
  void objectCreated() {
    const std::scoped_lock lock(mutex_);
    ++objects_;
    changed_.notify_all();
  }

  void objectReleased() {
    const std::scoped_lock lock(mutex_);
    --objects_;
    changed_.notify_all();
  }

  void waitUntilIdle() {
    std::unique_lock lock(mutex_);
    while (true) {
      changed_.wait(lock, [this] { return objects_ == 0; });
      if (!changed_.wait_for(lock, kIdleExit, [this] { return objects_ != 0; })) {
        return;
      }
    }
  }

  // After CoSuspendClassObjects, a client that connected in the meantime still finishes.
  void waitForNoObjects() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return objects_ == 0; });
  }

private:
  std::mutex mutex_;
  std::condition_variable changed_;
  usize objects_ = 0;
};

class Service final : public IOpenBloodService {
public:
  Service(Worker& worker, Lifetime& lifetime) : worker_(worker), lifetime_(lifetime) { lifetime_.objectCreated(); }

  Service(const Service&) = delete;
  Service& operator=(const Service&) = delete;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
    if (!object) {
      return E_POINTER;
    }
    if (iid == IID_IUnknown || iid == __uuidof(IOpenBloodService)) {
      *object = static_cast<IOpenBloodService*>(this);
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }

  ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }

  ULONG STDMETHODCALLTYPE Release() override {
    const auto count = --references_;
    if (count == 0) {
      lifetime_.objectReleased();
      delete this;
    }
    return count;
  }

  HRESULT STDMETHODCALLTYPE Request(BSTR request, BSTR* response) override {
    if (!response) {
      return E_POINTER;
    }
    try {
      const auto answer = toUtf16(worker_.call(toUtf8(request ? std::wstring_view{request, SysStringLen(request)} : std::wstring_view{})));
      *response = SysAllocStringLen(answer.data(), static_cast<UINT>(answer.size()));
      return *response ? S_OK : E_OUTOFMEMORY;
    } catch (const std::exception& error) {
      Logger::error("Request failed: {}", error.what());
      *response = nullptr;
      return E_FAIL;
    }
  }

private:
  ~Service() = default;

  Worker& worker_;
  Lifetime& lifetime_;
  std::atomic<ULONG> references_{1};
};

class Factory final : public IClassFactory {
public:
  Factory(Worker& worker, Lifetime& lifetime) : worker_(worker), lifetime_(lifetime) {}

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
    if (!object) {
      return E_POINTER;
    }
    if (iid == IID_IUnknown || iid == IID_IClassFactory) {
      *object = static_cast<IClassFactory*>(this);
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }

  // The factory lives on the stack for the whole process.
  ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
  ULONG STDMETHODCALLTYPE Release() override { return 1; }

  HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID iid, void** object) override {
    if (outer) {
      return CLASS_E_NOAGGREGATION;
    }
    auto* service = new (std::nothrow) Service(worker_, lifetime_);
    if (!service) {
      return E_OUTOFMEMORY;
    }
    const auto result = service->QueryInterface(iid, object);
    service->Release();
    return result;
  }

  HRESULT STDMETHODCALLTYPE LockServer(const BOOL lock) override {
    if (lock) {
      lifetime_.objectCreated();
    } else {
      lifetime_.objectReleased();
    }
    return S_OK;
  }

private:
  Worker& worker_;
  Lifetime& lifetime_;
};

class ComApartment {
public:
  ComApartment() { check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "Initializing COM"); }
  ~ComApartment() { CoUninitialize(); }
  ComApartment(const ComApartment&) = delete;
  ComApartment& operator=(const ComApartment&) = delete;
};

i32 serve() {
  const ComApartment apartment;
  Worker worker;
  Lifetime lifetime;
  Factory factory(worker, lifetime);
  DWORD cookie = 0;
  check(CoRegisterClassObject(__uuidof(OpenBloodService), &factory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE | REGCLS_SUSPENDED, &cookie),
        "Registering the service class");
  check(CoResumeClassObjects(), "Accepting clients");
  Logger::info("Serving the OpenBlood COM service.");
  lifetime.waitUntilIdle();
  // New clients start another service from here on.
  CoSuspendClassObjects();
  lifetime.waitForNoObjects();
  CoRevokeClassObject(cookie);
  worker.stop();
  Logger::info("Exiting after {} s without clients.", kIdleExit.count());
  return 0;
}

class RegistryKey {
public:
  explicit RegistryKey(const std::wstring& path) {
    const auto result = RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key_, nullptr);
    if (result != ERROR_SUCCESS) {
      check(HRESULT_FROM_WIN32(result), "Creating the registry key");
    }
  }
  ~RegistryKey() { RegCloseKey(key_); }
  RegistryKey(const RegistryKey&) = delete;
  RegistryKey& operator=(const RegistryKey&) = delete;

  void set(const wchar_t* name, const std::wstring& value) {
    const auto result = RegSetValueExW(key_, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                                       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    if (result != ERROR_SUCCESS) {
      check(HRESULT_FROM_WIN32(result), "Writing the registry value");
    }
  }

private:
  HKEY key_{};
};

// Registers this executable for the current user, as an MSIX package does for the installed
// service. A development build calls this once after building.
void registerServer() {
  const auto executable = executablePath();
  const auto classKey = L"Software\\Classes\\CLSID\\" + guidText(__uuidof(OpenBloodService));
  RegistryKey(classKey).set(nullptr, L"OpenBlood service");
  RegistryKey(classKey + L"\\LocalServer32").set(nullptr, L"\"" + executable.wstring() + L"\"");

  ITypeLib* library = nullptr;
  check(LoadTypeLibEx(executable.c_str(), REGKIND_NONE, &library), "Loading the embedded type library");
  const auto registered = RegisterTypeLibForUser(library, const_cast<wchar_t*>(executable.c_str()), nullptr);
  library->Release();
  check(registered, "Registering the type library");

  const auto interfaceKey = L"Software\\Classes\\Interface\\" + guidText(__uuidof(IOpenBloodService));
  RegistryKey(interfaceKey).set(nullptr, L"IOpenBloodService");
  RegistryKey(interfaceKey + L"\\ProxyStubClsid32").set(nullptr, guidText(kUniversalMarshaler));
  RegistryKey typeLibrary(interfaceKey + L"\\TypeLib");
  typeLibrary.set(nullptr, guidText(LIBID_OpenBloodServiceLib));
  typeLibrary.set(L"Version", L"1.0");
}

void unregisterServer() {
  UnRegisterTypeLibForUser(LIBID_OpenBloodServiceLib, 1, 0, LOCALE_NEUTRAL, SYS_WIN64);
  RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\CLSID\\" + guidText(__uuidof(OpenBloodService))).c_str());
  RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\Interface\\" + guidText(__uuidof(IOpenBloodService))).c_str());
}

// Sends one request through COM, as the app does, and prints the response.
i32 callServer(const std::string& request) {
  const ComApartment apartment;
  IOpenBloodService* service = nullptr;
  check(CoCreateInstance(__uuidof(OpenBloodService), nullptr, CLSCTX_LOCAL_SERVER, __uuidof(IOpenBloodService), reinterpret_cast<void**>(&service)),
        "Starting the OpenBlood service");
  const auto text = toUtf16(request);
  BSTR argument = SysAllocStringLen(text.data(), static_cast<UINT>(text.size()));
  BSTR response = nullptr;
  const auto result = service->Request(argument, &response);
  SysFreeString(argument);
  service->Release();
  check(result, "Calling the OpenBlood service");
  fmt::println("{}", toUtf8(response ? std::wstring_view{response, SysStringLen(response)} : std::wstring_view{}));
  SysFreeString(response);
  return 0;
}

}  // namespace
}  // namespace ob::com

i32 main(const i32 argc, char** argv) try {
  ob::initLogging("open-blood-service");
  CLI::App cli{"The OpenBlood COM service. Windows starts it for the OpenBlood app.", "open-blood-service"};
  // COM passes -Embedding when it starts the server.
  cli.allow_extras();
  bool registerFlag = false;
  bool unregisterFlag = false;
  std::string request;
  cli.add_flag("--register", registerFlag, "Register this executable as the OpenBlood service for the current user");
  cli.add_flag("--unregister", unregisterFlag, "Remove the registration of the current user");
  cli.add_option("--call", request, "Send one JSON request to the registered service and print the response");
  try {
    cli.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return cli.exit(error);
  }
  if (registerFlag) {
    ob::com::registerServer();
    fmt::println("Registered {}", ob::com::executablePath().string());
    return 0;
  }
  if (unregisterFlag) {
    ob::com::unregisterServer();
    fmt::println("Removed the OpenBlood service registration.");
    return 0;
  }
  if (!request.empty()) {
    return ob::com::callServer(request);
  }
  const auto code = ob::com::serve();
  if (const auto path = ob::saveRequestedHidTrace()) {
    Logger::info("Saved the HID trace to {}.", path->string());
  }
  return code;
} catch (const TracedBaseError& error) {
  Logger::critical("{}", getExceptionChain(error));
  return 1;
} catch (const std::exception& error) {
  Logger::critical("Unexpected exception: {}", error.what());
  return 1;
}

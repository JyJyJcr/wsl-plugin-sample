#include <fstream>
#include <vector>
#include <codecvt>

#include "WslPluginApi.h"

std::ofstream g_logfile;

const WSLPluginAPIV1* g_api = nullptr;

std::vector<char> ReadFromSocket(SOCKET socket)
{
    // Simplfied error handling for the sake of the demo.
    int result = 0;
    int offset = 0;

    std::vector<char> content(1024);
    while ((result = recv(socket, content.data() + offset, 1024, 0)) > 0)
    {
        offset += result;
        content.resize(offset + 1024);
    }

    content.resize(offset);
    return content;
}

std::vector<const char*> arguments = { "/bin/true", nullptr };

HRESULT TestCommand(const WSLSessionInformation* Session, const WSLDistributionInformation* Distribution)
{
    if (Session == nullptr){
        return E_POINTER;
    }
    SOCKET socket{};
    HRESULT result;
    if (Distribution == nullptr){
        result = g_api->ExecuteBinary(Session->SessionId, arguments[0], arguments.data(), &socket);
    }else{
        result = g_api->ExecuteBinaryInDistribution(Session->SessionId, &Distribution->Id, arguments[0], arguments.data(), &socket);
    }

    g_logfile << "Exec on " << (Distribution == nullptr ? "VM" : "Distro");

    if (SUCCEEDED(result))
    {
        g_logfile <<" succeeded." << std::endl;
    }else{
        g_logfile <<" failed: " << result << std::endl;
    }

    // Read the process' output.
    auto output = ReadFromSocket(socket);
    closesocket(socket);

    return S_OK;
}

HRESULT OnVmStarted(const WSLSessionInformation* Session, const WSLVmCreationSettings* Settings)
{
    g_logfile << "VM created. SessionId=" << Session->SessionId
        << ", CustomConfigurationFlags=" << Settings->CustomConfigurationFlags << std::endl;

    TestCommand(Session, nullptr);
    return S_OK;
}

HRESULT OnVmStopping(const WSLSessionInformation* Session)
{
    g_logfile << "VM Stopping. SessionId=" << Session->SessionId << std::endl;

    TestCommand(Session, nullptr);
    return S_OK;
}

HRESULT OnDistroStarted(const WSLSessionInformation* Session, const WSLDistributionInformation* Distribution)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>, wchar_t> converter;

    g_logfile << "Distribution started. Sessionid= " << Session->SessionId << ", Name=" << converter.to_bytes(Distribution->Name)
        << ", Package=" << converter.to_bytes(Distribution->PackageFamilyName) << ", PidNs=" << Distribution->PidNamespace
        << ", InitPid=" << Distribution->InitPid << std::endl;

    TestCommand(Session, nullptr);
    TestCommand(Session, Distribution);
    return S_OK;
}

HRESULT OnDistroStopping(const WSLSessionInformation* Session, const WSLDistributionInformation* Distribution)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>, wchar_t> converter;

    g_logfile << "Distribution Stopping. SessionId=" << Session->SessionId << ", name=" << converter.to_bytes(Distribution->Name)
        << ", package=" << converter.to_bytes(Distribution->PackageFamilyName) << ", PidNs=" << Distribution->PidNamespace
        << ", InitPid=" << Distribution->InitPid << std::endl;

    TestCommand(Session, nullptr);
    TestCommand(Session, Distribution);
    return S_OK;
}

HRESULT OnDistroRegistered(const struct WSLSessionInformation* Session, const struct WslOfflineDistributionInformation* Distribution)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>, wchar_t> converter;

    g_logfile << "Distribution registeredd. SessionId=" << Session->SessionId << ", name=" << converter.to_bytes(Distribution->Name)
        << ", package=" << converter.to_bytes(Distribution->PackageFamilyName);

    return S_OK;
}

HRESULT OnDistroUnegistered(const struct WSLSessionInformation* Session, const struct WslOfflineDistributionInformation* Distribution)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>, wchar_t> converter;

    g_logfile << "Distribution unregistered. SessionId=" << Session->SessionId << ", name=" << converter.to_bytes(Distribution->Name)
        << ", package=" << converter.to_bytes(Distribution->PackageFamilyName);

    return S_OK;
}

// Entry point called by wslservice when the plugin is loaded.
EXTERN_C __declspec(dllexport) HRESULT WSLPLUGINAPI_ENTRYPOINTV1(const WSLPluginAPIV1* Api, WSLPluginHooksV1* Hooks)
{
    // Save the API methods to call them later.
    g_api = Api;

    // Open log file.
    g_logfile.open("C:\\wsl-plugin-demo.txt");
    if (!g_logfile)
    {
        // If the log file couldn't be opened, fail with an error.
        return E_ABORT;
    }

    g_logfile << "Plugin loaded. WSL version: " << Api->Version.Major << "." << Api->Version.Minor << "." << Api->Version.Revision
        << std::endl;

    // Require WSL >= 2.1.3 since we OnDistributionRegistered
    WSL_PLUGIN_REQUIRE_VERSION(2, 1, 3, Api);

    // Register the plugin hooks with WSL
    Hooks->OnVMStarted = &OnVmStarted;
    Hooks->OnVMStopping = &OnVmStopping;
    Hooks->OnDistributionStarted = &OnDistroStarted;
    Hooks->OnDistributionStopping = &OnDistroStopping;
    Hooks->OnDistributionRegistered = &OnDistroRegistered;
    Hooks->OnDistributionUnregistered = &OnDistroUnegistered;

    return S_OK;
}
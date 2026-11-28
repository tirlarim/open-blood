using System.Runtime.InteropServices;
using System.Runtime.InteropServices.Marshalling;
using System.Text.Json.Nodes;

namespace OpenBlood.Service;

// The OpenBlood service interface from src/platform/windows/com/OpenBloodService.idl. The
// generated COM interop marshals it without reflection, so trimmed builds keep it.
[GeneratedComInterface]
[Guid("D129B6BA-D1B6-448F-9EF9-0D5B311148D3")]
internal partial interface IOpenBloodService
{
    [return: MarshalAs(UnmanagedType.BStr)]
    string Request([MarshalAs(UnmanagedType.BStr)] string request);
}

public sealed record ServiceError(string Code, string Message);

public sealed class ServiceFailure(ServiceError error) : Exception(error.Message)
{
    public ServiceError Error { get; } = error;
}

// Sends version 1 JSON requests to open-blood-service, which Windows starts through COM.
// Calls block, so callers run them off the UI thread, one at a time.
public static partial class ServiceClient
{
    private static readonly Guid ServiceClass = new("EF7508CB-6268-425E-A224-F7535028390E");
    private const uint LocalServer = 0x4;
    private const int ClassNotRegistered = unchecked((int)0x80040154);
    private const int ServerExecutionFailed = unchecked((int)0x80080005);
    // The server process ended or restarted between calls.
    private static readonly int[] Disconnected = [unchecked((int)0x80010108), unchecked((int)0x800706BA), unchecked((int)0x800706BE)];

    private static readonly StrategyBasedComWrappers Wrappers = new();
    private static readonly Lock Gate = new();
    private static IOpenBloodService? _service;
    private static JsonObject? _sampleReplies;

    // Replies by method name that stand in for the service, for rendering screens without a
    // mouse (see MainWindow's --render). Each value is a whole response; null uses the service.
    public static JsonObject? SampleReplies
    {
        set
        {
            lock (Gate)
            {
                _sampleReplies = value;
            }
        }
    }

    [LibraryImport("ole32.dll")]
    private static partial int CoCreateInstance(in Guid classId, nint outer, uint context, in Guid interfaceId, out nint instance);

    public static JsonObject Request(string method, JsonObject? parameters = null)
    {
        var request = new JsonObject { ["version"] = 1, ["method"] = method };
        if (parameters is { Count: > 0 })
        {
            request["params"] = parameters.DeepClone();
        }
        var reply = SampleReply(method) ?? Call(request.ToJsonString());
        if (JsonNode.Parse(reply) is not JsonObject document || document["version"]?.GetValue<int>() != 1)
        {
            throw InvalidReply();
        }
        if (document["error"] is JsonObject error)
        {
            throw new ServiceFailure(new(error["code"]?.GetValue<string>() ?? "", error["message"]?.GetValue<string>() ?? ""));
        }
        return document["result"] as JsonObject ?? throw InvalidReply();
    }

    private static string? SampleReply(string method)
    {
        lock (Gate)
        {
            if (_sampleReplies is null)
            {
                return null;
            }
            return _sampleReplies[method]?.ToJsonString()
                ?? throw new ServiceFailure(new("unknown-method", $"No sample reply for {method}."));
        }
    }

    private static string Call(string request)
    {
        lock (Gate)
        {
            for (var attempt = 0; ; ++attempt)
            {
                try
                {
                    return Service().Request(request);
                }
                catch (COMException error) when (Disconnected.Contains(error.HResult) && attempt == 0)
                {
                    // Windows starts a new server on the next activation.
                    _service = null;
                }
                catch (COMException error)
                {
                    _service = null;
                    throw new ServiceFailure(new("transport", $"The OpenBlood service failed (0x{error.HResult:X8}). Refresh the mouse settings and try again."));
                }
            }
        }
    }

    private static IOpenBloodService Service()
    {
        if (_service is { } service)
        {
            return service;
        }
        var result = CoCreateInstance(ServiceClass, 0, LocalServer, typeof(IOpenBloodService).GUID, out var instance);
        if (result < 0)
        {
            var missing = result is ClassNotRegistered or ServerExecutionFailed;
            throw new ServiceFailure(new(missing ? "service-unavailable" : "transport", missing
                ? "Windows could not start the OpenBlood service. Reinstall OpenBlood. A development build needs the open_blood_service target of the engine built first."
                : $"Windows could not reach the OpenBlood service (0x{result:X8})."));
        }
        try
        {
            _service = (IOpenBloodService)Wrappers.GetOrCreateObjectForComInstance(instance, CreateObjectFlags.UniqueInstance);
            return _service;
        }
        finally
        {
            Marshal.Release(instance);
        }
    }

    private static ServiceFailure InvalidReply() => new(new("invalid-reply", "The OpenBlood service returned an invalid reply."));
}

# cython: language_level=3

from cpython.bytes cimport PyBytes_AS_STRING, PyBytes_FromStringAndSize, PyBytes_GET_SIZE
from libc.stdint cimport uint64_t
from libcpp cimport bool as cpp_bool
from libcpp.optional cimport optional
from libcpp.string cimport string

from os import fspath, stat
from pathlib import Path
from sys import exc_info

from .exceptions import (
    DegenerateFaceError,
    EmptyMeshError,
    InvalidMeshError,
    ResourceLimitError,
    UnsupportedFormatError,
)
from .types import ConversionLimits as PyConversionLimits
from .types import MeshInfo


cdef extern from "src/conversion.h" namespace "stl2obj":
    cdef enum class ConversionError:
        none
        invalid_argument
        format
        io
        cancelled

    cdef enum class MeshIssue:
        none
        malformed
        empty
        degenerate
        limit

    cdef cppclass LimitViolation:
        string limit
        uint64_t maximum
        uint64_t observed

    cdef cppclass ConversionResult:
        int code
        ConversionError error
        string message
        MeshIssue issue
        LimitViolation violation

    cdef cppclass BytesResult:
        ConversionResult status
        string data

    cdef cppclass ConversionLimits:
        optional[uint64_t] max_input_bytes
        optional[uint64_t] max_vertices
        optional[uint64_t] max_triangles
        optional[uint64_t] max_face_vertices

    cdef cppclass ConversionOptions:
        cpp_bool debug
        cpp_bool strict
        optional[double] weld_tolerance
        ConversionLimits limits
        void validate_welding(cpp_bool to_obj) except +

    ctypedef int (*ProgressCallback)(int, void*) noexcept

    cpp_bool valid_path_pair(const string& source, const string& destination, cpp_bool transcode) except +

    ConversionResult convert_utf8_with_options(
        const string& source, const string& destination,
        ProgressCallback progress, void* context, const ConversionOptions& options,
    ) except + nogil

    ConversionResult transcode_stl_utf8_with_options(
        const string& source, const string& destination, const string& mode,
        ProgressCallback progress, void* context, const ConversionOptions& options,
    ) except + nogil

    BytesResult convert_bytes_result(
        const char* data, size_t length, cpp_bool from_obj, const ConversionOptions& options,
    ) except + nogil

    BytesResult transcode_stl_bytes_result(
        const char* data, size_t length, const string& mode, const ConversionOptions& options,
    ) except + nogil


cdef extern from "src/inspection.h" namespace "stl2obj":
    cdef enum class MeshFormat:
        stl
        obj

    cdef enum class StlFormat:
        automatic
        ascii
        binary

    cdef cppclass Point:
        float operator[](size_t axis) const

    cdef cppclass Dimensions:
        double operator[](size_t axis) const

    cdef cppclass MeshStats:
        uint64_t triangles
        Point minimum
        Point maximum
        Dimensions dimensions() const

    cdef cppclass InspectionResult:
        ConversionResult status
        StlFormat encoding
        uint64_t file_size
        MeshStats stats

    InspectionResult inspect_mesh_utf8(
        const string& source, MeshFormat format, const ConversionOptions& options,
    ) except + nogil

    InspectionResult inspect_mesh_bytes_native "stl2obj::inspect_mesh_bytes"(
        const char* data, size_t length, MeshFormat format, const ConversionOptions& options,
    ) except + nogil


cdef extern from *:
    """
    // Cython's noexcept controls Python exception handling, while the
    // native callback signature also requires a C++ noexcept function.
    struct PythonProgress {
        int (*call)(int, void*);
        void* context;

        static int report(int increment, void* context) noexcept {
            const auto* progress = static_cast<const PythonProgress*>(context);
            return progress->call(increment, progress->context);
        }
    };
    """
    cdef cppclass PythonProgress:
        int (*call)(int, void*) noexcept
        void* context

        @staticmethod
        int report(int increment, void* context) noexcept


cdef class _ProgressState:
    cdef object callback
    cdef object error
    cdef object traceback


cdef int _report_progress(int increment, void* context) noexcept with gil:
    cdef _ProgressState state = <_ProgressState>context
    try:
        state.callback(increment)
    except BaseException as error:
        state.error = error
        state.traceback = exc_info()[2]
        return 1
    return 0


cdef str _path_string(object value, str parameter):
    path = fspath(value)
    if not isinstance(path, str):
        raise TypeError(f"{parameter} must be str or os.PathLike[str]")
    path = str.__str__(path)
    if not path or "\0" in path:
        raise ValueError(f"{parameter} must be nonempty and contain no NUL characters")
    return path


cdef bytes _preflight_filename(object path):
    # Keep pathlib's normalization and its current leading-dot rules.
    # Mask colons so MSVC does not strip an alternate data stream suffix.
    if not path.suffix:
        return b""
    return path.name.replace(":", "_").encode("utf-8", "replace")


cdef void _set_limits(ConversionOptions& options, object limits) except *:
    if limits is None:
        return
    if not isinstance(limits, PyConversionLimits):
        raise TypeError("limits must be ConversionLimits or None")
    if limits.max_input_bytes is not None:
        options.limits.max_input_bytes = optional[uint64_t](<uint64_t>limits.max_input_bytes)
    if limits.max_vertices is not None:
        options.limits.max_vertices = optional[uint64_t](<uint64_t>limits.max_vertices)
    if limits.max_triangles is not None:
        options.limits.max_triangles = optional[uint64_t](<uint64_t>limits.max_triangles)
    if limits.max_face_vertices is not None:
        options.limits.max_face_vertices = optional[uint64_t](<uint64_t>limits.max_face_vertices)


cdef bytes _mesh_bytes(object data, const ConversionLimits& limits):
    cdef uint64_t size
    if isinstance(data, bytes):
        size = PyBytes_GET_SIZE(data)
    elif isinstance(data, memoryview):
        size = data.nbytes
    else:
        raise TypeError("data must be bytes or memoryview")
    if limits.max_input_bytes.has_value() and size > limits.max_input_bytes.value():
        raise ResourceLimitError("max_input_bytes", limits.max_input_bytes.value(), size)
    if type(data) is bytes:
        return data
    if isinstance(data, bytes):
        return PyBytes_FromStringAndSize(PyBytes_AS_STRING(data), PyBytes_GET_SIZE(data))
    return data.tobytes()


cdef void _set_weld_tolerance(ConversionOptions& options, object value) except *:
    if value is None:
        options.weld_tolerance.reset()
    elif isinstance(value, bool) or not isinstance(value, (int, float)):
        raise TypeError("weld_tolerance must be a number or None")
    else:
        try:
            options.weld_tolerance = optional[double](<double>value)
        except OverflowError:
            raise ValueError("weld_tolerance must be finite") from None


cdef cpp_bool _strict_flag(object value) except *:
    if not isinstance(value, bool):
        raise TypeError("strict must be a bool")
    return value


cdef void _check_result(const ConversionResult& result) except *:
    if result.error == ConversionError.none:
        return
    message = result.message.decode("utf-8", "replace")
    if result.error == ConversionError.format:
        if result.issue == MeshIssue.limit:
            raise ResourceLimitError(
                result.violation.limit.decode("ascii"),
                result.violation.maximum, result.violation.observed, message,
            )
        if result.issue == MeshIssue.empty:
            raise EmptyMeshError(message)
        if result.issue == MeshIssue.degenerate:
            raise DegenerateFaceError(message)
        raise InvalidMeshError(message)
    if result.error == ConversionError.invalid_argument:
        raise ValueError(message)
    if result.error == ConversionError.io:
        raise OSError(message)
    raise RuntimeError(message)


cdef MeshFormat _mesh_format(object value) except *:
    if not isinstance(value, str):
        raise TypeError("format must be a string")
    name = str.lower(value)
    if name == "obj":
        return MeshFormat.obj
    if name == "stl":
        return MeshFormat.stl
    raise UnsupportedFormatError("Expected STL or OBJ input")


cdef object _mesh_info(const InspectionResult& result, MeshFormat format):
    _check_result(result.status)
    encoding = None
    if result.encoding == StlFormat.ascii:
        encoding = "ascii"
    elif result.encoding == StlFormat.binary:
        encoding = "binary"

    bounds = None
    dimensions = None
    cdef Dimensions size
    if result.stats.triangles:
        bounds = (
            (result.stats.minimum[0], result.stats.minimum[1], result.stats.minimum[2]),
            (result.stats.maximum[0], result.stats.maximum[1], result.stats.maximum[2]),
        )
        size = result.stats.dimensions()
        dimensions = (size[0], size[1], size[2])

    return MeshInfo(
        "obj" if format == MeshFormat.obj else "stl",
        encoding, result.file_size, result.stats.triangles, bounds, dimensions,
    )


def inspect_mesh(src, *, strict=False, limits=None):
    source = _path_string(src, "src")
    stat(source)  # Preserve FileNotFoundError for a missing source.
    cdef MeshFormat format = _mesh_format(Path(source).suffix[1:])
    cdef ConversionOptions options
    options.strict = _strict_flag(strict)
    _set_limits(options, limits)
    cdef string cpp_src = source.encode("utf-8")
    cdef InspectionResult result
    with nogil:
        result = inspect_mesh_utf8(cpp_src, format, options)
    return _mesh_info(result, format)


def inspect_mesh_bytes(data, format, *, strict=False, limits=None):
    cdef MeshFormat cpp_format = _mesh_format(format)
    cdef ConversionOptions options
    options.strict = _strict_flag(strict)
    _set_limits(options, limits)
    cdef bytes payload = _mesh_bytes(data, options.limits)
    cdef const char* buffer = payload
    cdef size_t length = len(payload)
    cdef InspectionResult result
    with nogil:
        result = inspect_mesh_bytes_native(buffer, length, cpp_format, options)
    return _mesh_info(result, cpp_format)


cdef void _run_conversion(
    object src, object dst, cpp_bool debug, object mode, object callback,
    object progress_callback, object strict, object limits, object weld_tolerance=1e-4,
) except *:
    if callback is not None and not callable(callback):
        raise TypeError("callback must be callable")
    if progress_callback is not None and not callable(progress_callback):
        raise TypeError("progress_callback must be callable")

    source = _path_string(src, "src")
    destination = _path_string(dst, "dst")
    stat(source)  # Preserve FileNotFoundError for a missing source.
    destination_path = Path(destination)
    cdef cpp_bool transcode = mode is not None
    if not valid_path_pair(
        _preflight_filename(Path(source)),
        _preflight_filename(destination_path),
        transcode,
    ):
        if transcode:
            raise TypeError("STL mode conversion requires two STL paths")
        raise TypeError("Expected STL to OBJ or OBJ to STL")
    if not destination_path.parent.exists():
        raise OSError(f"{destination_path.parent} directory does not exist")

    cdef ConversionOptions options
    options.debug = debug
    options.strict = _strict_flag(strict)
    _set_limits(options, limits)
    if not transcode:
        _set_weld_tolerance(options, weld_tolerance)
        # Reject invalid options before wiring up completion and progress callbacks.
        options.validate_welding(destination_path.suffix.lower() == ".obj")

    # Validate the original paths' UTF-8 encoding after the argument checks.
    cdef string cpp_src = source.encode("utf-8")
    cdef string cpp_dst = destination.encode("utf-8")
    cdef string cpp_mode
    cdef ConversionResult result
    cdef _ProgressState state = None
    cdef PythonProgress bridge
    cdef ProgressCallback progress = NULL
    cdef void* context = NULL

    if progress_callback is not None:
        state = _ProgressState()
        state.callback = progress_callback
        bridge.call = _report_progress
        bridge.context = <void*>state
        progress = PythonProgress.report
        context = &bridge

    if not transcode:
        with nogil:
            result = convert_utf8_with_options(cpp_src, cpp_dst, progress, context, options)
    else:
        cpp_mode = mode.encode("utf-8")
        with nogil:
            result = transcode_stl_utf8_with_options(cpp_src, cpp_dst, cpp_mode, progress, context, options)

    if state is not None and state.error is not None:
        raise BaseException.with_traceback(state.error, state.traceback)
    if callback is not None:
        callback(result.code)
    else:
        _check_result(result)


cdef class Stl2Obj:
    def convert(self, src, dst, debug=True, callback=None, progress_callback=None, *, weld_tolerance=1e-4, strict=False, limits=None):
        """Convert an STL file to OBJ or an OBJ file to binary STL."""
        _run_conversion(src, dst, bool(debug), None, callback, progress_callback, strict, limits, weld_tolerance)

    def stl_mode_converter(self, src, dst, mode="AUTO", callback=None, progress_callback=None, *, strict=False, limits=None):
        """Convert between ASCII and binary STL, using mode as the input format."""
        if not isinstance(mode, str):
            raise TypeError("mode must be a string")
        if "\0" in mode:
            raise ValueError("mode must contain no NUL characters")
        _run_conversion(src, dst, False, mode, callback, progress_callback, strict, limits)

    def convert_bytes(self, data, src_format, dst_format, *, weld_tolerance=1e-4, strict=False, limits=None):
        """Convert STL bytes to OBJ or OBJ bytes to binary STL."""
        if not isinstance(src_format, str) or not isinstance(dst_format, str):
            raise TypeError("src_format and dst_format must be strings")
        source = str.lower(src_format)
        destination = str.lower(dst_format)
        cdef cpp_bool from_obj = (source, destination) == ("obj", "stl")
        if not from_obj and (source, destination) != ("stl", "obj"):
            raise UnsupportedFormatError("Expected STL to OBJ or OBJ to STL")

        cdef ConversionOptions options
        _set_limits(options, limits)
        cdef bytes payload = _mesh_bytes(data, options.limits)
        cdef const char* buffer = payload
        cdef size_t length = len(payload)
        cdef BytesResult result
        options.strict = _strict_flag(strict)
        _set_weld_tolerance(options, weld_tolerance)
        with nogil:
            result = convert_bytes_result(buffer, length, from_obj, options)
        _check_result(result.status)
        return <bytes>result.data

    def transcode_stl_bytes(self, data, mode="AUTO", *, strict=False, limits=None):
        """Convert STL bytes to the opposite encoding, using mode as the input format."""
        if not isinstance(mode, str):
            raise TypeError("mode must be a string")
        cdef string cpp_mode = str.encode(mode, "utf-8")
        cdef ConversionOptions options
        _set_limits(options, limits)
        cdef bytes payload = _mesh_bytes(data, options.limits)
        cdef const char* buffer = payload
        cdef size_t length = len(payload)
        cdef BytesResult result
        options.strict = _strict_flag(strict)
        with nogil:
            result = transcode_stl_bytes_result(buffer, length, cpp_mode, options)
        _check_result(result.status)
        return <bytes>result.data

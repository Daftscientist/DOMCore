#include <memory>
#include <vector>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace domcore {
class XPathResult;
namespace detail {
template<class T> const T& empty() { static const T value{}; return value; }
using Page = std::shared_ptr<dc_window>;
struct Reference {
    Page page;
    std::shared_ptr<void> handle;
};

template<class T, class F>
Reference adopt(const Page& page, T* ptr, F release)
{
    if (!ptr) return {page, {}};
    // Keep the page alive even during assignment of the last wrapper.
    return {page, std::shared_ptr<void>(ptr, [page, release](T* p) { release(p); })};
}

inline margen_str view(std::string_view value) { return {value.data(), value.size()}; }
inline std::string take(margen_string value)
{
    struct Guard { margen_string s; ~Guard() { margen_string_free(s); } } guard{value};
    return std::string(value.data ? value.data : "", value.len);
}
}

class DOMException : public std::runtime_error {
public:
    const margen_status code;
    explicit DOMException(margen_status status)
        : std::runtime_error(detail::take(margen_last_error_message())), code(status) {}
};

template<class T, auto release>
class Owned {
    T value_;
    detail::Page page_;
public:
    explicit Owned(T value, detail::Page page) : value_(value), page_(std::move(page)) {}
    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;
    Owned(Owned&& other) noexcept : value_(other.value_), page_(std::move(other.page_)) { other.value_ = {}; }
    ~Owned() {
        if constexpr (std::is_invocable_v<decltype(release), T*>) release(&value_);
        else release(value_);
    }
    const T* operator->() const { return &value_; }
};

class Object {
protected:
    detail::Page page_;
    std::shared_ptr<void> handle_;
    static void check(margen_status code) { if (code) throw DOMException(code); }
    void requireSameWindow(const Object& arg) const {
        if (arg && arg.page_ != page_) throw std::invalid_argument("Different windows");
    }
public:
    Object() = default;
    explicit Object(detail::Reference ref) : page_(std::move(ref.page)), handle_(std::move(ref.handle)) {}
    explicit operator bool() const { return bool(handle_); }
    bool operator==(const Object& other) const { return handle_.get() == other.handle_.get(); }
    template<class T> T* getNullable() const { return static_cast<T*>(handle_.get()); }
    template<class T> T* get() const {
        if (!handle_) throw std::logic_error("Null DOM object");
        return getNullable<T>();
    }
};

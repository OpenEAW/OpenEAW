#pragma once

#include <khepri/io/exceptions.hpp>
#include <khepri/io/stream.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

namespace openglyph::test {

// A read-only stream over data in memory.
class MemoryStream final : public khepri::io::Stream
{
public:
    explicit MemoryStream(std::string data) : m_data(std::move(data)) {}

    [[nodiscard]] bool readable() const noexcept override
    {
        return true;
    }
    [[nodiscard]] bool writable() const noexcept override
    {
        return false;
    }
    [[nodiscard]] bool seekable() const noexcept override
    {
        return true;
    }

    std::size_t read(void* buffer, std::size_t count) override
    {
        const auto bytes_read = m_data.copy(static_cast<char*>(buffer), count, m_position);
        m_position += bytes_read;
        return bytes_read;
    }

    std::size_t write(const void* /*buffer*/, std::size_t /*count*/) override
    {
        throw khepri::io::NotSupportedError();
    }

    long long seek(long long offset, khepri::io::SeekOrigin origin) override
    {
        const auto size = static_cast<long long>(m_data.size());
        const auto base = [&]() -> long long {
            switch (origin) {
            case khepri::io::SeekOrigin::current:
                return static_cast<long long>(m_position);
            case khepri::io::SeekOrigin::end:
                return size;
            case khepri::io::SeekOrigin::begin:
            default:
                return 0;
            }
        }();
        const auto position = base + std::clamp(offset, -base, size - base);
        m_position          = static_cast<std::size_t>(position);
        return position;
    }

private:
    std::string m_data;
    std::size_t m_position{0};
};

} // namespace openglyph::test

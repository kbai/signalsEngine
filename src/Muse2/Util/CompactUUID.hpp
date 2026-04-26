#include <iostream>
#include <chrono>
#include <random>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <array>
namespace muse2::util
{
    class CompactUUID {
private:
    std::random_device rd;
    std::mt19937_64 gen;
    std::uniform_int_distribution<int> printableDist;
    
    // Printable ASCII range: 33-126 (excluding space)
    static constexpr char MIN_PRINTABLE = '!';  // 33
    static constexpr char MAX_PRINTABLE = '~';  // 126
    static constexpr int PRINTABLE_RANGE = MAX_PRINTABLE - MIN_PRINTABLE + 1;
    
public:
    CompactUUID() : gen(rd()), printableDist(0, PRINTABLE_RANGE - 1) {}
    
    /**
     * Generate timestamp-based UUID and store in 15-byte buffer
     * Uses only printable ASCII characters (33-126)
     */
    void generateToBuffer15(char* buffer) {
        // Get current timestamp in milliseconds
        auto now = std::chrono::system_clock::now();
        auto duration = now.time_since_epoch();
        uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
        
        // Mix timestamp with high-resolution clock for more uniqueness
        auto hr_now = std::chrono::high_resolution_clock::now();
        auto hr_duration = hr_now.time_since_epoch();
        uint64_t hr_nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(hr_duration).count();
        
        // Convert to printable characters using base-encoding
        encodeToPrintable(buffer, timestamp, hr_nanos);
    }
    
    /**
     * Alternative: Use base62 encoding for more compact representation
     * Base62: 0-9, A-Z, a-z (62 characters total)
     */
    void generateBase62ToBuffer15(char* buffer) {
        // Get timestamp
        auto now = std::chrono::system_clock::now();
        auto duration = now.time_since_epoch();
        uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
        
        // Get high-resolution time
        auto hr_now = std::chrono::high_resolution_clock::now();
        auto hr_duration = hr_now.time_since_epoch();
        uint64_t hr_nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(hr_duration).count();
        
        // Combine for more uniqueness
        uint64_t combined = timestamp ^ (hr_nanos & 0xFFFFFFFF);
        uint64_t random_part = gen();
        
        // Base62 encode
        base62Encode(buffer, combined, random_part);
    }

    
    /**
     * Simple timestamp + random printable string
     */
    void generateSimplePrintable(char* buffer) {
        // Get current time with nanosecond precision
        auto now = std::chrono::high_resolution_clock::now();
        auto duration = now.time_since_epoch();
        uint64_t nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
        
        // Use timestamp as seed for printable chars
        uint64_t seed = nanos ^ (gen() << 32);
        
        // Generate 15 printable characters
        for (int i = 0; i < 15; i++) {
            // Mix seed for each character
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            int char_idx = (seed >> 32) % PRINTABLE_RANGE;
            buffer[i] = MIN_PRINTABLE + char_idx;
        }
        
        // Ensure null-terminated if used as string
        // buffer[15] = '\0'; // Only if buffer is 16 bytes
    }
    
private:
    void encodeToPrintable(char* buffer, uint64_t timestamp, uint64_t hr_nanos) {
        // Combine values
        uint64_t combined = timestamp ^ (hr_nanos & 0xFFFFFFFF);
        
        // Generate 15 printable characters
        for (int i = 0; i < 15; i++) {
            // Get 6 bits from combined value (6 bits = 0-63 range)
            int bits = (combined >> (i * 6)) & 0x3F;
            
            // Add some random variation
            bits ^= (hr_nanos >> (i * 4)) & 0x3F;
            
            // Map to printable range (33-126)
            // Ensure value is in range
            bits = bits % PRINTABLE_RANGE;
            
            buffer[i] = MIN_PRINTABLE + bits;
            
            // Mix in more randomness
            if (i % 3 == 0) {
                int random_char = printableDist(gen);
                buffer[i] = MIN_PRINTABLE + ((buffer[i] + random_char) % PRINTABLE_RANGE);
            }
        }
    }
    
    void base62Encode(char* buffer, uint64_t value1, uint64_t value2) {
        const char* base62_chars = 
            "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        
        // Encode 15 characters
        uint64_t combined = value1 ^ value2;
        
        for (int i = 14; i >= 0; i--) {
            int index = combined % 62;
            buffer[i] = base62_chars[index];
            combined /= 62;
        }
        
        // If we run out of bits, fill with random
        if (combined == 0) {
            for (int i = 0; i < 15; i++) {
                if (i < 8) {
                    // First 8 chars from timestamp part
                    int idx = (value1 >> (i * 6)) % 62;
                    buffer[i] = base62_chars[idx];
                } else {
                    // Last 7 chars from random part
                    int idx = (value2 >> ((i-8) * 6)) % 62;
                    buffer[i] = base62_chars[idx];
                }
            }
        }
    }
};

}
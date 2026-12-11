#ifndef INVOKER_H
#define INVOKER_H

#include <Windows.h>
#include <vector>
#include <iostream>

class ScriptContext
{
public:
    enum
    {
        MaxArguments = 32,
        ArgumentSize = 8
    };

protected:
    void* m_argumentBuffer;

    int m_numArguments;
    int m_numResults;

protected:
    inline ScriptContext() = default;

public:
    template<typename T>
    inline const T& GetArgument(int index)
    {
        auto functionData = (uintptr_t*)m_argumentBuffer;

        return *reinterpret_cast<T*>(&functionData[index]);
    }

    template<typename T>
    inline void SetArgument(int index, const T& value)
    {
        auto functionData = (uintptr_t*)m_argumentBuffer;

        //static_assert(sizeof(T) <= ArgumentSize, _("Argument size of T"));

        if (sizeof(T) < ArgumentSize)
        {
            *reinterpret_cast<uintptr_t*>(&functionData[index]) = 0;
        }

        *reinterpret_cast<T*>(&functionData[index]) = value;
    }

    template<typename T>
    inline const T& CheckArgument(int index)
    {
        const auto& argument = GetArgument<T>(index);

        if (argument == T())
        {
            //throw std::runtime_error(va("Argument at index %d was null.", index));
        }

        return argument;
    }

    inline int GetArgumentCount()
    {
        return m_numArguments;
    }

    template<typename T>
    inline void Push(const T& value)
    {
        auto functionData = (uintptr_t*)m_argumentBuffer;

        //static_assert(sizeof(T) <= ArgumentSize, _("Argument size of T"));

        if (sizeof(T) < ArgumentSize)
        {
            *reinterpret_cast<uintptr_t*>(&functionData[m_numArguments]) = 0;
        }

        *reinterpret_cast<T*>(&functionData[m_numArguments]) = value;
        m_numArguments++;
    }

    template<typename T>
    inline void SetResult(const T& value)
    {
        auto functionData = (uintptr_t*)m_argumentBuffer;

        if (sizeof(T) < ArgumentSize)
        {
            *reinterpret_cast<uintptr_t*>(&functionData[0]) = 0;
        }

        *reinterpret_cast<T*>(&functionData[0]) = value;

        m_numResults = 1;
        m_numArguments = 0;
    }

    template<typename T>
    inline T GetResult()
    {
        auto functionData = (uintptr_t*)m_argumentBuffer;

        return *reinterpret_cast<T*>(functionData);
    }

    inline void* GetArgumentBuffer()
    {
        return m_argumentBuffer;
    }
};

class ScriptContextRaw : public ScriptContext
{
public:
    inline ScriptContextRaw(void* functionBuffer, int numArguments)
    {
        m_argumentBuffer = functionBuffer;

        m_numArguments = numArguments;
        m_numResults = 0;
    }
};

class ScriptContextBuffer : public ScriptContext
{
private:
    uint8_t m_functionData[MaxArguments][ArgumentSize];

public:
    inline ScriptContextBuffer()
    {
        m_argumentBuffer = &m_functionData;

        m_numArguments = 0;
        m_numResults = 0;
    }
};


struct scrVector2
{
    alignas(8) float x;
    alignas(8) float y;
    alignas(8) float z;
};

struct alignas(16) scrVec3N
{
    float x;
    float y;
    float z;
};

struct scrVectorSpace
{
    scrVector2* outVectors[4];
    scrVec3N inVectors[4];
};

class scrNativeCallContext
{
public:
    void* m_pReturn; // +0
    uint32_t m_nArgCount; // +8
    void* m_pArgs; // +16

    uint32_t m_nDataCount; // +24

    // scratch space for vector things
    scrVectorSpace m_vectorSpace;
    uint8_t pad[96];
public:

public:
    template<typename T>
    inline T GetArgument(int idx)
    {
        intptr_t* arguments = (intptr_t*)m_pArgs;

        return *(T*)&arguments[idx];
    }

    template<typename T>
    inline void SetArgument(int idx, T value)
    {
        intptr_t* arguments = (intptr_t*)m_pArgs;

        *(T*)&arguments[idx] = value;
    }

    template<typename T>
    inline void SetResult(int idx, T value)
    {
        intptr_t* returnValues = (intptr_t*)m_pReturn;

        *(T*)&returnValues[idx] = value;
    }

    inline int GetArgumentCount()
    {
        return m_nArgCount;
    }

    template<typename T>
    inline T GetResult(int idx)
    {
        intptr_t* returnValues = (intptr_t*)m_pReturn;

        return *(T*)&returnValues[idx];
    }

    inline void* GetArgumentBuffer()
    {
        return m_pArgs;
    }

    // copy vector3 pointer results to the initial argument
    inline void SetVectorResults()
    {
        for (size_t i = 0; i < m_nDataCount; i++)
        {
            auto outVector = m_vectorSpace.outVectors[i];
            const auto& inVector = m_vectorSpace.inVectors[i];

            outVector->x = inVector.x;
            outVector->y = inVector.y;
            outVector->z = inVector.z;
        }
    }

    inline const scrVec3N* GetVector()
    {
        return &m_vectorSpace.inVectors[0];
    }
};
static_assert(sizeof(scrNativeCallContext) == 0xE0);

class NativeContextRaw :
    public scrNativeCallContext
{
public:
    inline NativeContextRaw(void* buffer, int argumentCount)
    {
        m_pArgs = buffer;
        m_pReturn = buffer;

        m_nArgCount = argumentCount;
        m_nDataCount = 0;
    }

    inline void SetArgumentCount(int argumentCount)
    {
        m_nArgCount = argumentCount;
    }
};

class NativeContext : public scrNativeCallContext
{
private:
    // Configuration
    enum
    {
        MaxNativeParams = 32,
        ArgSize = 8,
    };

    // Anything temporary that we need
    uint8_t m_TempStack[MaxNativeParams * ArgSize];

public:
    inline NativeContext()
    {
        m_pArgs = &m_TempStack;
        m_pReturn = &m_TempStack;		// It's okay to point both args and return at 
        // the same pointer. The game should handle this.
        m_nArgCount = 0;
        m_nDataCount = 0;

        memset(m_TempStack, 0, sizeof(m_TempStack));
    }

    template <typename T>
    inline void Push(T value)
    {
        if (sizeof(T) > ArgSize)
        {
            throw "Argument has an invalid size";
        }
        else if (sizeof(T) < ArgSize)
        {
            // Ensure we don't have any stray data
            *reinterpret_cast<uintptr_t*>(m_TempStack + ArgSize * m_nArgCount) = 0;
        }

        *reinterpret_cast<T*>(m_TempStack + ArgSize * m_nArgCount) = value;
        m_nArgCount++;
    }

    inline void Reverse()
    {
        uintptr_t tempValues[MaxNativeParams];
        uintptr_t* args = (uintptr_t*)m_pArgs;

        for (int i = 0; i < m_nArgCount; i++)
        {
            int target = m_nArgCount - i - 1;

            tempValues[target] = args[i];
        }

        memcpy(m_TempStack, tempValues, sizeof(m_TempStack));
    }

    template <typename T>
    inline T GetResult()
    {
        return *reinterpret_cast<T*>(m_TempStack);
    }
};

struct NativeHash
{
public:
    explicit inline NativeHash(uint64_t hash)
    {
        m_hash = hash;
    }

    inline uint64_t GetHash() const
    {
        return m_hash;
    }

    inline bool operator==(const NativeHash& right) const
    {
        return m_hash == right.m_hash;
    }

    inline bool operator!=(const NativeHash& right) const
    {
        return !(*this == right);
    }

private:
    uint64_t m_hash;
};

typedef void(__cdecl* NativeHandler)(scrNativeCallContext* context);

#include <unordered_map>
#include <vector>
#include <functional>
#include <atomic>
#include <mutex>

struct pass
{
    template<typename ...T> pass(T...) {}
};

namespace invoker
{
    void __declspec(noinline) invoke_native(scrNativeCallContext*, __int64);

    bool init();
    void install_insert_hook();

    NativeHandler break_native(uint64_t);
    NativeHandler fix_native(uint64_t);
    NativeHandler hook_native(uint64_t, NativeHandler);
    NativeHandler get_native_handler(uint64_t);

    void set_hook_enabled(bool value);
    bool get_hook_enabled();

    __int64 get_shellcode();

    void schedule_on_game_thread(std::function<void()> task);
    bool is_game_thread_ready();

    template<typename R, typename... Args>
    static inline R Invoke(uintptr_t Hash, Args... args)
    {
        NativeContext cxt;

        pass{ ([&]()
        {
            cxt.Push(args);
        }(), 1)... };

        invoke_native(&cxt, Hash);

        if constexpr (!std::is_void_v<R>)
        {
            return cxt.GetResult<R>();
        }
    }
}

#endif
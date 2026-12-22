-- Stress actor mailboxes with many tokens circulating through a worker ring.
-- Keep the defaults small enough for CI; use EMILUA_TEST_STRESS_NACTORS,
-- EMILUA_TEST_STRESS_TOKENS, and EMILUA_TEST_STRESS_LAPS for heavier local
-- runs.
local NACTORS = 128
local TOKENS = 128
local LAPS = 10
local PAYLOAD = string.rep('ring-stress', 8)

local inbox = require 'inbox'
local system = require 'system'

if system.environment.EMILUA_TEST_STRESS_NACTORS then
    NACTORS = system.environment.EMILUA_TEST_STRESS_NACTORS + 0
end
if system.environment.EMILUA_TEST_STRESS_TOKENS then
    TOKENS = system.environment.EMILUA_TEST_STRESS_TOKENS + 0
end
if system.environment.EMILUA_TEST_STRESS_LAPS then
    LAPS = system.environment.EMILUA_TEST_STRESS_LAPS + 0
end
assert(NACTORS > 0)
assert(TOKENS > 0)
assert(LAPS > 0)

if _CONTEXT ~= 'main' then
    local config = inbox:receive()
    local next = config.next
    local host = config.host
    local id = config.id

    for _ = 1, TOKENS * LAPS do
        local message = inbox:receive()
        assert(message.token >= 1 and message.token <= TOKENS)
        assert(message.lap >= 1 and message.lap <= LAPS)
        assert(message.hop == id)
        assert(message.payload == PAYLOAD)

        if id == NACTORS then
            if message.lap == LAPS then
                host:send{ token = message.token, done = true }
            else
                next:send{
                    token = message.token,
                    lap = message.lap + 1,
                    hop = 1,
                    payload = PAYLOAD,
                }
            end
        else
            next:send{
                token = message.token,
                lap = message.lap,
                hop = id + 1,
                payload = PAYLOAD,
            }
        end
    end
else
    -- Add three more runner threads when the build supports context thread
    -- pools. spawn_context_threads() fails with ENOSYS for
    -- thread_support_level < 2; the test remains useful as a single-threaded
    -- stress test there.
    pcall(spawn_context_threads, 3)

    local actors = {}
    for id = 1, NACTORS do
        actors[id] = spawn_vm('.')
    end

    for id = 1, NACTORS do
        actors[id]:send{
            next = actors[id % NACTORS + 1],
            host = inbox,
            id = id,
        }
    end

    for token = 1, TOKENS do
        actors[1]:send{ token = token, lap = 1, hop = 1, payload = PAYLOAD }
    end

    local seen = {}
    for _ = 1, TOKENS do
        local message = inbox:receive()
        local token = message.token
        assert(message.done == true)
        assert(token >= 1 and token <= TOKENS)
        assert(seen[token] ~= true)
        seen[token] = true
    end
    print('OK')
end

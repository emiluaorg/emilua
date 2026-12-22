-- Stress subprocess-based actor mailboxes by circulating tokens through a
-- worker ring. Keep the defaults small enough for CI; use
-- EMILUA_TEST_STRESS_IPC_NACTORS, EMILUA_TEST_STRESS_IPC_TOKENS, and
-- EMILUA_TEST_STRESS_IPC_LAPS for heavier local runs.
local NACTORS = 16
local TOKENS = 64
local LAPS = 10
local PAYLOAD = string.rep('ipc-ring-stress', 4)

local inbox = require 'inbox'
local system = require 'system'

if system.environment.EMILUA_TEST_STRESS_IPC_NACTORS then
    NACTORS = system.environment.EMILUA_TEST_STRESS_IPC_NACTORS + 0
end
if system.environment.EMILUA_TEST_STRESS_IPC_TOKENS then
    TOKENS = system.environment.EMILUA_TEST_STRESS_IPC_TOKENS + 0
end
if system.environment.EMILUA_TEST_STRESS_IPC_LAPS then
    LAPS = system.environment.EMILUA_TEST_STRESS_IPC_LAPS + 0
end
assert(NACTORS > 0)
assert(TOKENS > 0)
assert(LAPS > 0)

local function spawn_actor()
    return spawn_vm{
        module = '.',
        subprocess = {
            stdout = 'share',
            stderr = 'share',
            environment = system.environment,
        },
    }
end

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
    local actors = {}
    for id = 1, NACTORS do
        actors[id] = spawn_actor()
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

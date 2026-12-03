#include <Windows.h>
#include <bcrypt.h>

#include "SessionManager.h"

#include <algorithm>
#include <cstring>
#include "Net/NetError.h"
#include "Codec/Protocol.h"

#pragma comment(lib, "bcrypt.lib")

bool SessionManager::AddSession(int clientId)
{
    // 해당 clientId 를 갖는 요소가 있는지 검색 후
    // 아직 없으면 추가 후 true 반환
    // 이미 있으면 false 반환
    return m_sessions.try_emplace(clientId, clientId).second;
}

HelloResult SessionManager::HandleHello(int clientId, std::uint8_t version, const std::string& nickname)
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end())
        return HelloResult::InvalidSession;

    Session& session = it->second;
    if (session.m_state != SessionState::Connected)
        return HelloResult::InvalidSession;

    // 버전 검사
    if (version != PROTOCOL_VERSION)
        return HelloResult::VersionMismatch;

    // 닉네임 검사
    if (nickname.empty())
        return HelloResult::InvalidName;

    // 로비 입장 승인 전에 접속 중인 모든 참가자의 이름을 비교한다.
    // 종료 중인 세션은 제외하며, 끊긴 자리의 복구는 아래 재접속 경로에서 처리한다.
    for (const auto& entry : m_sessions)
    {
        const Session& other = entry.second;
        if (entry.first == clientId || !other.m_hasIdentity)
            continue;

        if ((other.m_state == SessionState::Lobby || other.m_state == SessionState::InGame) &&
            other.m_playerName == nickname)
        {
            return HelloResult::DuplicateName;
        }
    }

    // [11/30] 재접속: 끊긴 자리와 닉네임이 같으면 인원 검사 없이 같은 playerId 로 판 참가자에 다시 넣는다
    for (auto seat = m_detachedSeats.begin(); seat != m_detachedSeats.end(); ++seat)
    {
        if (seat->nickname != nickname)
            continue;
        std::uint64_t rejoinToken = 0;
        if (!TryGenerateToken(rejoinToken))
            return HelloResult::InternalError;
        session.m_identity.playerId = seat->playerId;
        session.m_identity.token = rejoinToken;
        session.m_hasIdentity = true;
        session.m_playerName = nickname;
        session.m_state = SessionState::Lobby;
        session.m_ready = false;
        session.m_rejoinBaselineId = 0;
        m_roundClientIds.push_back(clientId);
        m_detachedSeats.erase(seat);
        return HelloResult::Accepted;
    }

    // 인원 초과 검사
    constexpr int MAX_PLAYERS = 3;
    int participantCount = static_cast<int>(m_detachedSeats.size());   // [11/30] 끊긴 자리도 판이 끝날 때까지 차지

    for (const auto& entry : m_sessions)
    {
        const Session& currentSession = entry.second;

        if (currentSession.m_state == SessionState::Lobby ||
            currentSession.m_state == SessionState::InGame)
        {
            ++participantCount;
        }
    }

    if (participantCount >= MAX_PLAYERS)
        return HelloResult::LobbyFull;

    // 토큰 발급 검사
    std::uint64_t token = 0;

    if (!TryGenerateToken(token))
        return HelloResult::InternalError;

    // 모든 검사 통과
    session.m_identity.playerId = m_nextPlayerId++;
    session.m_identity.token = token;
    session.m_hasIdentity = true;

    session.m_playerName = nickname;
    session.m_state = SessionState::Lobby;

    return HelloResult::Accepted;
}

void SessionManager::LogSessions() const
{
    net::Log("SessionManager", "Sessions: %zu", m_sessions.size());
    for (const auto& [clientId, session] : m_sessions)
    {
        const char* state = "Unknown";
        switch (session.m_state)
        {
        case SessionState::Connected:
            state = "Connected";
            break;
        case SessionState::Lobby:
            state = "Lobby";
            break;
        case SessionState::InGame:
            state = "InGame";
            break;
        case SessionState::Closing:
            state = "Closing";
            break;
        }
        net::Log(
            "SessionManager",
            "clientId=%d playerName=%s playerId=%d token=%llu state=%s ready=%s",
            clientId,
            session.m_playerName.c_str(),
            session.m_identity.playerId,
            static_cast<unsigned long long>(session.m_identity.token),
            state,
            session.m_ready ? "true" : "false");
    }
}

bool SessionManager::BeginClosing(int clientId)
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || it->second.m_state == SessionState::Closing)
        return false;

    Session& session = it->second;
    session.m_state = SessionState::Closing;
    session.m_tcpCleanupPending = true;
    session.m_udpCleanupPending = session.m_udpBound;
    return true;
}

void SessionManager::OnChannelCleaned(int clientId, SessionChannel channel)
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || it->second.m_state != SessionState::Closing)
        return;

    Session& session = it->second;
    if (channel == SessionChannel::Tcp)
        session.m_tcpCleanupPending = false;
    else
        session.m_udpCleanupPending = false;

    if (!session.m_tcpCleanupPending && !session.m_udpCleanupPending)
        m_sessions.erase(it);
}

bool SessionManager::TryGenerateToken(std::uint64_t& outToken)
{
    outToken = 0;
    std::uint64_t token = 0;

    do
    {
        NTSTATUS status = BCryptGenRandom(
            nullptr,
            reinterpret_cast<PUCHAR>(&token),
            static_cast<ULONG>(sizeof(token)),
            BCRYPT_USE_SYSTEM_PREFERRED_RNG);

        if (status < 0)
            return false;

    } while (token == 0);

    outToken = token;
    return true;
}

bool SessionManager::OnUdpBound(const SessionIdentity& identity, std::uint32_t ip, std::uint16_t port, int& outClientId)
{
    for (auto& [clientId, session] : m_sessions)
    {
        if (!session.m_hasIdentity || session.m_identity.token != identity.token)
            continue;

        // token 은 맞는데 playerId 가 다르면 잘못된 요청
        if (session.m_identity.playerId != identity.playerId)
            return false;

        // 로비·게임 중인 세션만 (Closing 은 거절)
        if (session.m_state != SessionState::Lobby && session.m_state != SessionState::InGame)
            return false;

        session.m_udpIp = ip;
        session.m_udpPort = port;
        session.m_udpBound = true;
        outClientId = clientId;
        return true;
    }
    return false;	// 그런 token 을 가진 세션 없음
}

bool SessionManager::TryGetClientByUdp(std::uint64_t token, std::uint32_t ip, std::uint16_t port, int& outClientId) const
{
    for (const auto& [clientId, session] : m_sessions)
    {
        if (!session.m_udpBound || session.m_state == SessionState::Closing)
            continue;
        if (session.m_identity.token == token &&
            session.m_udpIp == ip && session.m_udpPort == port)
        {
            outClientId = clientId;
            return true;
        }
    }
    return false;
}

bool SessionManager::TryGetIdentity(int clientId, SessionIdentity& outIdentity) const
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || !it->second.m_hasIdentity)
        return false;
    outIdentity = it->second.m_identity;
    return true;
}

bool SessionManager::TryGetState(int clientId, SessionState& outState) const
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end())
        return false;

    outState = it->second.m_state;
    return true;
}

bool SessionManager::TryGetPlayerId(int clientId, int& outPlayerId) const
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || !it->second.m_hasIdentity)
        return false;

    outPlayerId = it->second.m_identity.playerId;
    return true;
}

bool SessionManager::SetReady(int clientId, bool ready)
{
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end())
        return false;

    Session& session = it->second;

    if (session.m_state != SessionState::Lobby)
        return false;

    // 초기 상태 전송 단계에 들어간 뒤에는 준비 변경을 거절한다.
    if (!m_roundClientIds.empty())
        return false;

    // 준비하려면 UDP 바인딩이 완료되어 있어야 한다.
    if (ready && !session.m_udpBound)
        return false;

    session.m_ready = ready;
    return true;
}

bool SessionManager::AllReady() const
{
    constexpr int MIN_PLAYERS = 2;
    constexpr int MAX_PLAYERS = 3;

    int participantCount = 0;

    for (const auto& [clientId, session] : m_sessions)
    {
        // 이미 게임 중인 참가자가 있으면 새 게임을 시작하지 않는다.
        if (session.m_state == SessionState::InGame)
            return false;

        // 승인 전 접속과 종료 중인 세션은 참가 인원에서 제외한다.
        if (session.m_state != SessionState::Lobby)
            continue;

        ++participantCount;

        if (!session.m_hasIdentity ||
            !session.m_ready ||
            !session.m_udpBound)
        {
            return false;
        }
    }

    return participantCount >= MIN_PLAYERS &&
        participantCount <= MAX_PLAYERS;
}

std::vector<int> SessionManager::BeginBaseline(
    std::uint32_t baselineId)
{
    // 이미 참가자를 확정한 상태라면 중복 시작을 거절한다.
    if (!m_roundClientIds.empty())
        return {};

    // 호출자가 검사했더라도 여기서 다시 시작 조건을 확인한다.
    if (!AllReady())
        return {};

    std::vector<int> clientIds;

    for (const auto& [clientId, session] : m_sessions)
    {
        if (session.m_state == SessionState::Lobby)
            clientIds.push_back(clientId);
    }

    // 이번 초기 상태의 식별 번호와 참가자 목록을 저장한다.
    m_baselineId = baselineId;
    m_roundClientIds = clientIds;

    for (int clientId : m_roundClientIds)
    {
        Session& session = m_sessions.at(clientId);
        session.m_baselineAcked = false;
    }

    // GameServer가 이 목록을 대상으로 초기 상태를 전송한다.
    return clientIds;
}

// [11/30] 혼자 플레이: 보낸 사람 1명으로 판을 연다 (로비 최소 인원 2명 규칙과 별도)
std::vector<int> SessionManager::BeginSoloBaseline(int clientId, std::uint32_t baselineId)
{
    if (!m_roundClientIds.empty())
        return {};                                      // 이미 판 준비·진행 중
    for (const auto& [id, s] : m_sessions)
        if (s.m_state == SessionState::InGame)
            return {};

    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end())
        return {};
    Session& session = it->second;
    if (session.m_state != SessionState::Lobby || !session.m_hasIdentity || !session.m_udpBound)
        return {};

    session.m_ready = true;
    session.m_baselineAcked = false;
    m_baselineId = baselineId;
    m_roundClientIds = { clientId };
    return m_roundClientIds;
}

std::vector<RoundUdpTarget> SessionManager::GetRoundUdpTargets() const
{
    std::vector<RoundUdpTarget> targets;

    for (int clientId : m_roundClientIds)
    {
        auto it = m_sessions.find(clientId);
        if (it == m_sessions.end())
            continue;                                   // 이미 삭제된 세션

        const Session& session = it->second;
        if (session.m_state != SessionState::InGame || !session.m_udpBound)
            continue;

        targets.push_back({
            clientId,
            session.m_identity.playerId,
            session.m_identity.token,
            session.m_udpIp,
            session.m_udpPort });
    }
    return targets;
}

bool SessionManager::OnBaselineAck(int clientId, std::uint32_t baselineId)
{
    // 현재 진행 중인 초기 상태 전송에 대한 ACK인지 확인한다.
    if (m_roundClientIds.empty() || baselineId != m_baselineId)
        return false;

    // 이번 판에 참가하기로 확정된 클라이언트만 집계한다.
    const auto participant = std::find(
        m_roundClientIds.begin(), m_roundClientIds.end(), clientId);

    if (participant == m_roundClientIds.end())
        return false;

    auto sender = m_sessions.find(clientId);
    if (sender == m_sessions.end())
        return false;

    Session& session = sender->second;
    if (session.m_state != SessionState::Lobby || session.m_baselineAcked)
        return false;

    session.m_baselineAcked = true;

    // 확정된 참가자 전원이 로비에 남아 있고 ACK를 보냈는지 확인한다.
    for (int roundClientId : m_roundClientIds)
    {
        auto it = m_sessions.find(roundClientId);
        if (it == m_sessions.end() ||
            it->second.m_state != SessionState::Lobby ||
            !it->second.m_baselineAcked)
        {
            return false;
        }
    }

    // 전원 확인이 끝난 뒤에 상태를 함께 변경한다.
    for (int roundClientId : m_roundClientIds)
        m_sessions.at(roundClientId).m_state = SessionState::InGame;

    m_roundStarted = true;                              // [11/30]
    return true;
}

bool SessionManager::CancelBaselineOnDisconnect(int clientId)
{
    const auto participant = std::find(m_roundClientIds.begin(), m_roundClientIds.end(), clientId);
    const auto sender = m_sessions.find(clientId);
    // 전원 ACK 후에는 진행 중인 게임의 일반 퇴장은 취소하지 않는다.
    // [11/30] 로비로 복귀한(Lobby 상태) 참가자가 나가도 이미 시작된 판은 취소하지 않는다
    if (m_roundStarted || m_baselineId == 0 || participant == m_roundClientIds.end() ||
        sender == m_sessions.end() || sender->second.m_state != SessionState::Lobby)
    {
        return false;
    }

    std::vector<int> readyClientIds;
    for (int roundClientId : m_roundClientIds)
    {
        if (roundClientId == clientId)
            continue;
        const auto it = m_sessions.find(roundClientId);
        if (it != m_sessions.end() && it->second.m_state == SessionState::Lobby &&
            it->second.m_hasIdentity && it->second.m_udpBound && it->second.m_ready)
        {
            readyClientIds.push_back(roundClientId);
        }
    }

    // 이전 baselineId의 ACK는 이후 집계하지 않는다.
    ReturnToLobby();

    constexpr std::size_t MIN_PLAYERS = 2;
    if (readyClientIds.size() >= MIN_PLAYERS)
    {
        for (int readyClientId : readyClientIds)
            m_sessions.at(readyClientId).m_ready = true;
    }
    return true;
}

bool SessionManager::HasRoundParticipants() const
{
    for (int clientId : m_roundClientIds)
    {
        const auto it = m_sessions.find(clientId);
        if (it != m_sessions.end() &&
            (it->second.m_state == SessionState::Lobby || it->second.m_state == SessionState::InGame))
        {
            return true;
        }
    }
    return false;
}

void SessionManager::ReturnToLobby()
{
    for (int clientId : m_roundClientIds)
    {
        auto it = m_sessions.find(clientId);
        if (it == m_sessions.end())
            continue;

        Session& session = it->second;
        // 종료 중인 세션을 다시 로비로 돌리지 않는다. 초기 상태 전송 중의 로비 세션도 정리한다.
        if (session.m_state != SessionState::InGame && session.m_state != SessionState::Lobby)
            continue;

        session.m_state = SessionState::Lobby;
        session.m_ready = false;
        session.m_baselineAcked = false;
        // 식별 정보와 UDP 바인딩은 같은 연결의 다음 판에서 재사용한다.
    }

    m_roundClientIds.clear();
    m_baselineId = 0;
    m_roundStarted = false;                             // [11/30]
    m_detachedSeats.clear();                            // [11/30] 판이 끝나면 재접속 자리도 사라진다
    for (auto& entry : m_sessions)
        entry.second.m_rejoinBaselineId = 0;
}

// [11/30] 로비로 복귀: InGame → Lobby. 판 참가자 목록(m_roundClientIds)에는 남겨 두어 판이 끝날 때까지 탱크를 유지한다
bool SessionManager::DetachFromRound(int clientId)
{
    if (!m_roundStarted)
        return false;
    if (std::find(m_roundClientIds.begin(), m_roundClientIds.end(), clientId) == m_roundClientIds.end())
        return false;
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || it->second.m_state != SessionState::InGame)
        return false;

    Session& session = it->second;
    session.m_state = SessionState::Lobby;
    session.m_ready = false;
    session.m_baselineAcked = false;
    session.m_rejoinBaselineId = 0;
    return true;
}

// =============================================================================
// [11/30] 재접속
// =============================================================================
bool SessionManager::DetachOnDisconnect(int clientId)
{
    if (!m_roundStarted)
        return false;
    auto pos = std::find(m_roundClientIds.begin(), m_roundClientIds.end(), clientId);
    if (pos == m_roundClientIds.end())
        return false;
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || !it->second.m_hasIdentity ||
        (it->second.m_state != SessionState::InGame && it->second.m_state != SessionState::Lobby))
        return false;

    m_detachedSeats.push_back({ it->second.m_identity.playerId, it->second.m_playerName });
    m_roundClientIds.erase(pos);                        // 연결된 참가자 목록에서만 뺀다 (탱크·자리는 유지)
    return true;
}

bool SessionManager::IsRejoinable(int clientId) const
{
    if (!m_roundStarted ||
        std::find(m_roundClientIds.begin(), m_roundClientIds.end(), clientId) == m_roundClientIds.end())
        return false;
    auto it = m_sessions.find(clientId);
    return it != m_sessions.end() && it->second.m_state == SessionState::Lobby;
}

std::vector<int> SessionManager::GetRejoinableClientIds() const
{
    std::vector<int> out;
    for (int clientId : m_roundClientIds)
        if (IsRejoinable(clientId))
            out.push_back(clientId);
    return out;
}

bool SessionManager::BeginRejoin(int clientId, std::uint32_t baselineId)
{
    if (!IsRejoinable(clientId))
        return false;
    Session& session = m_sessions.at(clientId);
    if (!session.m_udpBound)
        return false;
    session.m_rejoinBaselineId = baselineId;
    session.m_baselineAcked = false;
    return true;
}

bool SessionManager::OnRejoinAck(int clientId, std::uint32_t baselineId)
{
    if (!IsRejoinable(clientId))
        return false;
    Session& session = m_sessions.at(clientId);
    if (session.m_rejoinBaselineId == 0 || session.m_rejoinBaselineId != baselineId)
        return false;
    session.m_rejoinBaselineId = 0;
    session.m_baselineAcked = true;
    session.m_state = SessionState::InGame;
    return true;
}

// [11/15] 로비 상태 ------------------------------------------------------------
void SessionManager::GetLobbyEntries(std::vector<LobbyPlayerInfo>& out) const
{
    out.clear();
    for (const auto& [clientId, session] : m_sessions)      // m_sessions 는 clientId 순 (std::map)
    {
        if (!session.m_hasIdentity ||
            (session.m_state != SessionState::Lobby && session.m_state != SessionState::InGame))
            continue;

        LobbyPlayerInfo info;
        info.playerId = static_cast<std::uint32_t>(session.m_identity.playerId);
        // [12/03] 판에 들어가 있으면 게임 중, 로비에서는 준비 여부 (예전: 준비 여부만 보내서
        //   게임 중인 사람은 '준비 완료', 재접속을 마친 사람은 '대기 중'으로 보였다)
        if (session.m_state == SessionState::InGame)
            info.status = LOBBY_INGAME;
        else
            info.status = session.m_ready ? LOBBY_READY : LOBBY_WAITING;
        const std::size_t n = std::min<std::size_t>(session.m_playerName.size(), LOBBY_NAME_LEN - 1);
        std::memcpy(info.nickname, session.m_playerName.data(), n);
        out.push_back(info);
    }
    std::sort(out.begin(), out.end(),
        [](const LobbyPlayerInfo& a, const LobbyPlayerInfo& b) { return a.playerId < b.playerId; });
}

void SessionManager::GetLobbyClientIds(std::vector<int>& out) const
{
    out.clear();
    for (const auto& [clientId, session] : m_sessions)
    {
        if (session.m_hasIdentity &&
            (session.m_state == SessionState::Lobby || session.m_state == SessionState::InGame))
            out.push_back(clientId);
    }
}

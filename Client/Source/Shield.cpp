#include "Shield.h"

#include "Game/GameTypes.h"

Shield::Shield(std::uint32_t serverTick, const ShieldPose& pose)
    : m_renderPos{ pose.pos[0], pose.pos[1], pose.pos[2] },
      m_renderYaw(pose.yaw)
{
	ApplyPose(serverTick, pose);
}

bool Shield::ApplyPose(std::uint32_t serverTick, const ShieldPose& pose)
{
	interp::Snap sample;
	sample.tick = serverTick;
	sample.pos = { pose.pos[0], pose.pos[1], pose.pos[2] };
	sample.yawDeg = pose.yaw;
	return m_poses.Push(sample);
}

void Shield::Interpolate(double renderTick)
{
	m_poses.Sample(renderTick, m_renderPos, m_renderYaw);
}
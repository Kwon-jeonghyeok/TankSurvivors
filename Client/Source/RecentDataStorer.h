#include <map>
#include <vector>
#include <algorithm>

// ----------------------------------------
// 
// RecentPosStor : 물체의 위치/방향을 저장
// 시간/
//
// ----------------------------------------

class PosStor
{
public:
	PosStor(std::uint32_t time = 0, float pos[] = nullptr, float yaw = 0)
	{
		m_Time = time;
		for (int i = 0; i < 3; i++) m_Pos[i] = pos[i];
		m_Yaw = yaw;
	}
	std::uint32_t const ordernum() {
		return m_Time;
	}

	std::uint32_t m_Time;
	float m_Pos[3];
	float m_Yaw;
};

class RecentPosStor
{
public:
	class MiniStor
	{
	public:
		~MiniStor()
		{
			for (auto clip = clips.begin(); clip != clips.end();)
			{
				delete& clip;
			}
			clips.clear();
		};
		void Update(PosStor* newdata);
		void Update(std::uint32_t time, float pos[], float yaw);
		bool Cleanup(int n);
		bool Cleanup_Time(std::uint32_t t);
		void SetAlive(bool alive) { this->alive = alive; };
		bool GetAlive() { return alive; };
		int ReturnSize() { return clips.size(); };
		std::vector<PosStor*> clips;
	private:
		bool alive = true;
	};
private:
	std::map<std::uint32_t, MiniStor> datamap = {};
public:
	~RecentPosStor()
	{
		Cleanup(0);
	}
	void Update(std::uint32_t id, PosStor* newdata);
	void Update(std::uint32_t id, std::uint32_t time, float pos[], float yaw);
	int Cleanup(int n);
	int Cleanup_Time(std::uint32_t t, bool delete_empty = false);
	void Cleanup_Dead();
	bool if_ID_Exists(std::uint32_t id);
	MiniStor* find(std::uint32_t id);
};
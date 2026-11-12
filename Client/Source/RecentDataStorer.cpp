#include "RecentDataStorer.h"

void RecentPosStor::MiniStor::Update(PosStor* newdata)	//new PosStor() 로 데이터 추가
{
	clips.push_back(newdata);
}

void RecentPosStor::MiniStor::Update(std::uint32_t time, float pos[], float yaw)	//요소 직접 입력으로 데이터 추가
{
	clips.push_back(new PosStor(time, pos, yaw));
}

bool RecentPosStor::MiniStor::Cleanup(int n)		//정렬, 가장 최근의 요소 n개만을 남기고 모두 삭제
{
	std::sort(clips.begin(), clips.end(),
		[](PosStor* a, PosStor* b) {return (a->m_Time) > (b->m_Time); });
	while (clips.size() > n)
	{
		delete clips[n];
		clips.erase(clips.begin() + n);
	};
	return (clips.size() == n);
};

bool RecentPosStor::MiniStor::Cleanup_Time(std::uint32_t t)		//정렬, t보다 오래된 정보는 모두 삭제
{
	if (clips.size() > 0)
	{
		std::sort(clips.begin(), clips.end(),
			[](PosStor* a, PosStor* b) {return (a->m_Time) > (b->m_Time); });
		for (auto clip = clips.begin(); clip != clips.end();)
		{
			if ((*clip)->m_Time < t)
			{
				clip = clips.erase(clip);
			}
			else ++clip;
		}
	}
	if (clips.empty())
	{
		return 0;
	}
	return 1;
};

int RecentPosStor::Cleanup(int n)		//요소를 n개로 줄인다.
{
	int count = 0;
	for (auto& pair : datamap)
	{
		if (pair.second.Cleanup(n))
		{
			count++;
		}
	}
	if (n <= 0) datamap.clear();
	return count;
};

int RecentPosStor::Cleanup_Time(std::uint32_t t, bool delete_empty)	//시간 t 이전의 기록을 지운다. delete_empty = true라면 비어 있는 pair는 지운다.
{
	int count = 0;
	for (auto pair = datamap.begin(); pair != datamap.end();)
	{
		if (pair->second.Cleanup_Time(t))
		{
			++pair;
		}
		else
		{
			if (delete_empty) pair = datamap.erase(pair);
			else ++pair;
			count++;
		}
	}
	return count;
};

void RecentPosStor::Cleanup_Dead()	//시간 t 이전의 기록을 지운다. delete_empty = true라면 비어 있는 pair는 지운다.
{
	for (auto pair = datamap.begin(); pair != datamap.end();)
	{
		if (pair->second.GetAlive())
		{
			++pair;
		}
		else
		{
			pair->second.Cleanup(0);
			pair = datamap.erase(pair);
		}
	}
};

void RecentPosStor::Update(std::uint32_t id, PosStor* newdata)		//id 이미 존재시 해당 id를 찾아 정보 추가, 없을 경우 map에 id 추가
{
	if (if_ID_Exists(id))
	{
		auto res = datamap.find(id);
		res->second.Update(newdata);
	}
	else
	{
		datamap[id] = RecentPosStor::MiniStor();
		datamap[id].Update(newdata);
	}
}

void RecentPosStor::Update(std::uint32_t id, std::uint32_t time, float pos[], float yaw)		//id 이미 존재시 해당 id를 찾아 정보 추가, 없을 경우 map에 id 추가
{
	if (if_ID_Exists(id))
	{
		auto res = datamap.find(id);
		res->second.Update(time, pos, yaw);
	}
	else
	{
		datamap[id] = RecentPosStor::MiniStor();
		datamap[id].Update(time, pos, yaw);
	}
}

bool RecentPosStor::if_ID_Exists(std::uint32_t id)				//개체 ID 입력시 존재 여부 확인 가능
{
	return datamap.count(id);
};

RecentPosStor::MiniStor* RecentPosStor::find(std::uint32_t id)				//ID에 대응되는 개체 
{
	auto result = datamap.find(id);
	if (result != datamap.end()) return &(result->second);
	return nullptr;
};
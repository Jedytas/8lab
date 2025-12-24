#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace std;

struct Config
{
    static constexpr int MAX_LEVEL=10;
    static constexpr float EXPERIENCE_LVL=120.0f;
    static constexpr int T=60;
    static constexpr int T_ITER=3;
    static constexpr int T_EVENT=5;
    static constexpr int T_AUCTION=6;
    static constexpr int COLONIES=4;
    static constexpr float INIT_BALANCE=600.0f;
};

struct Modifiers
{
    float incomeMul=1.0f;
    float incomeAdd=0.0f;
    float expenseMul=1.0f;
    float expenseAdd=0.0f;
    float balanceAdd=0.0f;
    float expAdd=0.0f;
};

struct Colony;

struct ArtifactState
{
    int id=-1;
    int n=0;
    int m=0;
    int cyclesLeft=0;
    int itersLeft=0;
    bool expireEvent=false;
    bool expireAuct=false;
    bool levelGiven=false;
    bool expenseCut81=false;
    bool active=false;

    void clear()
    {
        id=-1;
        n=m=0;
        cyclesLeft=itersLeft=0;
        expireEvent=expireAuct=false;
        levelGiven=false;
        expenseCut81=false;
        active=false;
    }

    bool isEmpty() const { return !active; }

    void apply(int newId, int nParam, int mParam)
    {
        clear();
        id=newId;
        n=nParam;
        m=mParam;
        active=true;
        switch (id)
        {
        case 2:
            cyclesLeft=n;
            itersLeft=m;
            expireEvent=true;
            break;
        case 26:
            itersLeft=n;
            expireAuct=true;
            break;
        case 65:
            cyclesLeft=n;
            expireEvent=true;
            break;
        case 81:
            cyclesLeft=n;
            itersLeft=m;
            expireAuct=true;
            break;
        case 91:
            cyclesLeft=n;
            expireEvent=true;
            break;
        default:
            break;
        }
    }

    void onEvent() { if (expireEvent) clear(); }
    void onAuction() { if (expireAuct) clear(); }

    void tickCycle(Colony& c, Modifiers& mod) noexcept;
};

struct Colony
{
    int level=1;
    float balance=Config::INIT_BALANCE;
    float income=0.0f;
    float expenses=0.0f;
    float experience=0.0f;
    bool alive=true;
    bool won=false;
    ArtifactState artifact;

    explicit Colony(float inc, float exp)
        : income(inc), expenses(exp) {}

    void updateOneCycle(int cycle)
    {
        if (!alive || won) return;

        Modifiers mod;
        if (!artifact.isEmpty())
        {
            artifact.tickCycle(*this, mod);
        }

        float effIncome=income * mod.incomeMul + mod.incomeAdd;
        float effExpense=expenses * mod.expenseMul - mod.expenseAdd;
        if (effExpense < 0.0f) effExpense=0.0f;

        float prevBalance=balance;
        balance += effIncome - effExpense + mod.balanceAdd;

        float delta=balance - prevBalance + mod.expAdd;
        experience += delta;
        if (experience < 0.0f) experience=0.0f;

        if (experience >= Config::EXPERIENCE_LVL)
        {
            experience=0.0f;
            level=min(Config::MAX_LEVEL, level + 1);
        }

        if (level >= Config::MAX_LEVEL) {
            won=true;
        }
        if (balance < 0.0f) {
            alive=false;
        }
    }
};

void ArtifactState::tickCycle(Colony& c, Modifiers& mod) noexcept
{
    if (!active) return;

    switch (id)
    {
    case 2:
        if (!levelGiven)
        {
            c.level=min(Config::MAX_LEVEL, c.level + n);
            if (c.level >= Config::MAX_LEVEL) c.won=true;
            levelGiven=true;
        }
        mod.balanceAdd+=c.income * (static_cast<float>(n) / 100.0f);
        if (cyclesLeft > 0) --cyclesLeft;
        if (itersLeft > 0)
        {
            itersLeft=max(0, itersLeft - Config::T_ITER);
        }
        break;

    case 26:
        mod.expAdd+=c.experience * (static_cast<float>(n) / 100.0f);
        if (itersLeft > 0)
        {
            mod.incomeMul*=2.0f;
            itersLeft=max(0, itersLeft - Config::T_ITER);
        }
        break;

    case 65:
        if (cyclesLeft > 0)
        {
            mod.expAdd+=static_cast<float>(n);
            --cyclesLeft;
        }
        mod.expenseMul*=0.5f;
        break;

    case 81:
        if (!expenseCut81)
        {
            c.expenses=max(0.0f, c.expenses - c.income * (static_cast<float>(n) / 100.0f));
            expenseCut81=true;
        }
        if (cyclesLeft > 0)
        {
            mod.incomeAdd+=static_cast<float>(n);
            --cyclesLeft;
        }
        else if (itersLeft > 0)
        {
            mod.incomeAdd+=static_cast<float>(n);
            itersLeft=max(0, itersLeft - Config::T_ITER);
        }
        mod.balanceAdd+=c.income * (static_cast<float>(n) / 100.0f);
        break;

    case 91:
        mod.incomeAdd+=c.balance * (static_cast<float>(n) / 100.0f);
        if (cyclesLeft > 0)
        {
            float reduceMul=1.0f - static_cast<float>(n) / 100.0f;
            if (reduceMul < 0.0f) reduceMul=0.0f;
            mod.expenseMul*=reduceMul;
            --cyclesLeft;
        }
        break;

    default:
        break;
    }

    if (!expireEvent && !expireAuct && cyclesLeft <= 0 && itersLeft <= 0)
    {
        clear();
    }
}

struct Artifact
{
    int id;
    int n;
    int m;
    float cost;
};

class ArtifactFactory
{
public:
    explicit ArtifactFactory(mt19937& gen) : rng(gen) {}

    Artifact createRandom()
    {
        uniform_int_distribution<int> idDist(0, 4);
        uniform_int_distribution<int> nDist(1, 5);
        uniform_int_distribution<int> mDist(1, 3);
        int ids[]={2, 26, 65, 81, 91};
        int id=ids[idDist(rng)];
        int n=nDist(rng);
        int m=mDist(rng);
        float cost=120.0f + n * 25.0f + m * 10.0f;
        return Artifact{ id, n, m, cost };
    }

private:
    mt19937& rng;
};

class Agent
{
public:
    float computeBid(const Colony& c, const Artifact& a) const
    {
        if (!c.alive || c.won) return 0.0f;

        float safety=c.balance - c.expenses * 2.0f;
        if (safety <= 0.0f) return 0.0f;

        float value=evaluateValue(c, a);
        float maxAffordable=max(0.0f, min(c.balance, safety * 0.7f));
        float bid=min(value, maxAffordable);
        if (bid < 0.0f) bid=0.0f;
        return bid;
    }

private:
    float evaluateValue(const Colony& c, const Artifact& a) const
    {
        float baseMargin=max(0.0f, c.income - c.expenses);
        float urgency=(c.balance < c.expenses * 3.0f) ? 1.3f : 1.0f;

        switch (a.id)
        {
        case 2:  return (80.0f * a.n + 20.0f * baseMargin) * urgency;
        case 26: return (55.0f * a.n + 15.0f * baseMargin) * urgency;
        case 65: return (45.0f * a.n + 10.0f * baseMargin) * urgency;
        case 81: return (70.0f * a.n + 25.0f * baseMargin) * urgency;
        case 91: return (60.0f * a.n + 18.0f * baseMargin) * urgency;
        default: return 0.0f;
        }
    }
};

void applyEnvironmentEvent(Colony& c, mt19937& rng)
{
    bernoulli_distribution storm(0.5);
    int g=20;
    int j=15;
    if (storm(rng))
    {
        c.income   -= g;
        c.expenses += j;
        if (c.income < 0.0f) c.income=0.0f;
        cout << "  - Пылевая буря: доход -" << g << ", расход +" << j << "\n";
    }
    else
    {
        c.income   += g;
        c.expenses -= j;
        if (c.expenses < 0.0f) c.expenses=0.0f;
        cout << "  - Ренессанс: доход +" << g << ", расход -" << j << "\n";
    }
}

void runAuction(vector<Colony>& colonies, ArtifactFactory& factory, Agent& agent)
{
    Artifact art=factory.createRandom();
    cout << "  [Аукцион] Артефакт " << art.id
         << " (n=" << art.n << ", m=" << art.m << ", cost~" << art.cost << ")\n";

    float bestBid=-1.0f;
    size_t winnerIdx=colonies.size();

    for (size_t i=0; i<colonies.size(); ++i)
    {
        Colony& c=colonies[i];
        if (!c.alive || c.won || !c.artifact.isEmpty()) continue;

        float bid=agent.computeBid(c, art);
        cout << "    Colony#" << i << " bid=" << fixed << setprecision(1) << bid
             << " bal=" << c.balance << "\n";

        if (bid > bestBid && bid <= c.balance)
        {
            bestBid=bid;
            winnerIdx=i;
        }
    }

    if (winnerIdx < colonies.size() && bestBid > 0.0f)
    {
        colonies[winnerIdx].balance -= bestBid;
        colonies[winnerIdx].artifact.apply(art.id, art.n, art.m);
        cout << "    -> Победитель Colony#" << winnerIdx << " платит " << bestBid << "\n";
    }
    else
    {
        cout << "    Ставок нет\n";
    }
}

int main()
{
    setlocale(LC_ALL, "Rus");
    mt19937 rng(static_cast<unsigned>(
        chrono::high_resolution_clock::now().time_since_epoch().count()));
    ArtifactFactory factory(rng);
    Agent agent;

    vector<Colony> colonies;
    vector<float> incomes={ 70.0f, 80.0f, 90.0f, 100.0f };
    vector<float> expenses={ 40.0f, 45.0f, 55.0f, 65.0f };
    for (size_t i=0; i<incomes.size() && colonies.size() < Config::COLONIES; ++i)
    {
        colonies.emplace_back(incomes[i], expenses[i]);
    }

    for (int t=1; t <= Config::T; ++t)
    {
        bool isEventCycle=(t % Config::T_EVENT)==0;
        bool isAuctionCycle=(t % Config::T_AUCTION)==0;

        cout << "\nЦикл " << t << "\n";

        for (size_t i=0; i<colonies.size(); ++i)
        {
            colonies[i].updateOneCycle(t);
            const Colony& c=colonies[i];
            cout << "  Colony#" << i
                 << " lvl=" << c.level
                 << " bal=" << fixed << setprecision(1) << c.balance
                 << " inc=" << c.income
                 << " expns=" << c.expenses
                 << " xp=" << c.experience
                 << (c.alive ? "" : " [DEAD]")
                 << (c.won ? " [WIN]" : "")
                 << "\n";
        }

        if (isEventCycle)
        {
            cout << "  Событие среды:\n";
            for (auto& c : colonies)
            {
                if (!c.alive) continue;
                applyEnvironmentEvent(c, rng);
                c.artifact.onEvent();
            }
        }

        if (isAuctionCycle)
        {
            runAuction(colonies, factory, agent);
            for (auto& c : colonies) c.artifact.onAuction();
        }

        bool allDone=all_of(colonies.begin(), colonies.end(),
                            [](const Colony& c){ return !c.alive || c.won; });
        if (allDone)
            break;
    }

    int wins=0, deaths=0;
    for (const auto& c : colonies)
    {
        if (c.won)   ++wins;
        if (!c.alive) ++deaths;
    }

    cout << "\nИтог: победы=" << wins << ", потери=" << deaths << "\n";
    return 0;
}

#ifndef HOUSEHOLD
#define HOUSEHOLD

#include <fstream>
#include "repast_hpc/AgentId.h"
#include "repast_hpc/SharedContext.h"
#include "repast_hpc/SharedDiscreteSpace.h"
#include "repast_hpc/Random.h"
#include "Location.h"


class Household{
private:
	repast::AgentId householdId;
	Location* assignedField;
	int maizeStorage;
	int age;
	int deathAge;
	float deathsWitnessed;
	float needs;
	float tensionFactor;

	std::ofstream out;

	// Migration Feature
	int currentHarvest; // H_i(t)
	int lastHarvest; // H_i(t-1)
	double deathsWitnessed = 0.0;   // W_i(t): PLACEHOLDER until tension is merged

public:
	Household(repast::AgentId id,int a, int deathAge, int mStorage, float tFact, float deaths);
	~Household();

	/* Required Getters */
	virtual repast::AgentId& getId() { return householdId; }
	virtual const repast::AgentId& getId() const { return householdId; }

	/* Getters specific to this kind of Agent */
	Location* getAssignedField(){return assignedField; }
	int getMaizeStorage() const { return maizeStorage; }
	int splitMaizeStored(double percentage);
	bool checkMaize(float needs);
	bool death();
	bool fission(int minFissionAge, int maxFissionAge, double gen, double fProb);
	void nextYear(floads needs, int maxStorage);
	bool speaksPositively(int buffer, double wMax) const;
	void chooseField(Location* Field);
	void witnessDeath(double val);
	void grieve(float deathDecay);
	float calculateNeeds(int baseNeed, float tensionConst);
	float getDeaths();

	void writeOutputToFile(int year);
	
};

#endif

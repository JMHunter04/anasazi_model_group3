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
	double deathAge;
	double baseDeathAge;   // death age at birth, before community adjustment
	float deathsWitnessed;
	float needs;
	float tensionFactor;

	std::ofstream out;

	// Migration Feature
	int currentHarvest; // H_i(t)
	int lastHarvest; // H_i(t-1)

public:
	Household(repast::AgentId id, int a, int deathAge, int mStorage, float tFact, float deaths);
	~Household();

	/* Required Getters */
	virtual repast::AgentId& getId() { return householdId; }
	virtual const repast::AgentId& getId() const { return householdId; }

	/* Getters specific to this kind of Agent */
	Location* getAssignedField(){return assignedField; }
	int getAge() const { return age; }
	int getMaizeStorage() const { return maizeStorage; }
	int getLastHarvest() const { return lastHarvest; }
	int getCurrentHarvest() const { return currentHarvest; }
	double getDeathAge() const { return deathAge; }
	double getBaseDeathAge() const { return baseDeathAge; }
	int splitMaizeStored(double percentage);
	bool checkMaize(float needs);
	bool death();
	bool fission(int minFissionAge, int maxFissionAge, double gen, double fProb);
	void nextYear(float needs, int maxStorage);
	bool speaksPositively(int buffer, double wMax) const;
	void chooseField(Location* Field);

	/* Setters */
	void setDeathAge(double newDeathAge) { deathAge = newDeathAge; }
	void witnessDeath(double val);
	void grieve(float deathDecay);
	float calculateNeeds(int baseNeed, float tensionConst);
	float getDeaths();

	void writeOutputToFile(int year);
	
};

#endif

#ifndef HOUSEHOLD
#define HOUSEHOLD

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

	// Migration Feature
	int currentHarvest; // H_i(t)
	int lastHarvest; // H_i(t-1)
	double deathsWitnessed = 0.0;   // W_i(t): PLACEHOLDER until tension is merged

public:
	Household(repast::AgentId id,int a, int deathAge, int mStorage);
	~Household();

	/* Required Getters */
	virtual repast::AgentId& getId() { return householdId; }
	virtual const repast::AgentId& getId() const { return householdId; }

	/* Getters specific to this kind of Agent */
	Location* getAssignedField(){return assignedField; }
	int getMaizeStorage() const { return maizeStorage; }
	int splitMaizeStored(double percentage);
	bool checkMaize(int needs);
	bool death();
	bool fission(int minFissionAge, int maxFissionAge, double gen, double fProb);
	void nextYear(int needs, int maxStorage);
	bool speaksPositively(int buffer, double wMax) const;
	void chooseField(Location* Field);
};

#endif

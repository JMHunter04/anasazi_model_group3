#include <fstream>
#include "Household.h"
#include "repast_hpc/AgentId.h"
#include "repast_hpc/SharedContext.h"
#include "repast_hpc/SharedDiscreteSpace.h"
#include <stdio.h>
#include "repast_hpc/Random.h"
#include <string>

#include <stdlib.h>

Household::Household(repast::AgentId id, int a, int deAge, int mStorage, float tFact, float deaths)
{
	householdId = id;
	age = a;
	deathAge = deAge;
	baseDeathAge = deAge;
	maizeStorage = mStorage;
	assignedField = NULL;
	currentHarvest = -1;   // no harvest yet
	lastHarvest = -1;      // so the household cannot report in its first year
	deathsWitnessed = deaths;
	needs = 800; //hardcode rn, initialise only
	tensionFactor = tFact;

	//out.open("Household" + std::to_string(householdId.id()));
	//out << "Year, Household_ID, Witnessed,  Needs, Storage, Age, Death_Age" << endl;
}

Household::~Household()
{
	//out.close();
}

void Household::writeOutputToFile(int year)
{
	//out << year << "," <<  householdId.id() << "," << deathsWitnessed << "," << needs << "," << maizeStorage << "," << age << "," << deathAge <<std::endl;
}

int Household::splitMaizeStored(double percentage)
{
	int maizeEndowment;
	maizeEndowment = maizeStorage * percentage;
	maizeStorage = maizeStorage - maizeEndowment;
	return maizeEndowment;
}

bool Household::checkMaize(float needs) //inefficiency in naming etc. needs can now be stored in this class
{
	if((assignedField->getExpectedYield() + maizeStorage) > needs)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool Household::death()
{
	if(age>=deathAge)
	{
			return true;
	}
	else
	{
		return false;
	}
}

bool Household::fission(int minFissionAge, int maxFissionAge, double gen, double fProb)
{
	if((age>=minFissionAge && age<=maxFissionAge) && (gen <= fProb))
	{
			return true;
	}
	else
	{
		return false;
	}
}

void Household::nextYear(float needs, int maxStorage)
{
	age++;
	lastHarvest = currentHarvest;                              // this year's becomes last year's
	currentHarvest = assignedField->getExpectedYield();        // new harvest
	maizeStorage = currentHarvest + maizeStorage - needs;      // harvest in, 800 kg eaten
	if (maizeStorage > maxStorage) maizeStorage = maxStorage;  // storage cap
}

void Household::chooseField(Location* Field)
{
	//set the old location as emtpy
	if (assignedField!=NULL) assignedField->setState(0);

	//set the new location as a field
	Field->setState(2);

	assignedField = Field;
}

bool Household::speaksPositively(int buffer, double wMax) const
{
	if (lastHarvest < 0) return false;            // first year: nothing to compare
	return (currentHarvest >= lastHarvest)        // H_i(t) >= H_i(t-1)
		&& (maizeStorage >= buffer)               // S_i(t) >= B
		&& (deathsWitnessed < wMax);              // W_i(t) < w_max
}
void Household::witnessDeath(double val)
{
	if(deathsWitnessed <100){
		deathsWitnessed = deathsWitnessed + val;
	}
}

void Household::grieve(float deathDecay)
{
	if(deathsWitnessed >deathDecay){
		deathsWitnessed = deathsWitnessed - deathDecay;
	}
}

float Household::calculateNeeds(int baseNeed, float tensionConst)   
{
	//float tension = deathsWitnessed * tensionConst;
	//needs = baseNeed * (1 +  exp(tension) * tensionFactor * !!deathsWitnessed) ; //!!deathswitnessed = 0 for no deaths witnessed, 1 for any deaths witnessed
	if(deathsWitnessed > 0){

		float tension = tensionConst * exp(deathsWitnessed);
		needs = baseNeed * (1 + tension * tensionFactor);
		//std::cout << "Tension = " << tension << std::endl; //DEBUG
	}

	return needs;
}

float Household::getDeaths()
{
	return deathsWitnessed;
}
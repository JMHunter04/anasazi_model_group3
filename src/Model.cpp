#include <stdio.h>
#include <vector>
#include <boost/mpi.hpp>
#include "repast_hpc/AgentId.h"
#include "repast_hpc/RepastProcess.h"
#include "repast_hpc/Utilities.h"
#include "repast_hpc/Properties.h"
#include "repast_hpc/initialize_random.h"
#include "repast_hpc/SVDataSetBuilder.h"
#include "repast_hpc/Point.h"
#include "repast_hpc/Random.h"
#include "repast_hpc/Schedule.h"
#include "repast_hpc/SharedContext.h"
#include "repast_hpc/SharedDiscreteSpace.h"
#include "repast_hpc/GridComponents.h"
#include <string>
#include <fstream>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <stdlib.h>
#include "repast_hpc/Moore2DGridQuery.h"

#include "Model.h"

namespace {

std::string csvStem(const std::string& filename)
{
    if (filename.size() >= 4 &&
        filename.compare(filename.size() - 4, 4, ".csv") == 0)
        return filename.substr(0, filename.size() - 4);

    return filename;
}

void openMetricCsv(std::ofstream& stream,
                   const std::string& path,
                   const char* header)
{
    stream.open(path);

    if (!stream)
        throw std::runtime_error("Cannot open metric CSV: " + path);

    stream.exceptions(std::ios::badbit | std::ios::failbit);

    stream << std::setprecision(
        std::numeric_limits<double>::max_digits10)
        << header << '\n';
}

}

// substracts b<T> to a<T>
template <typename T>
void substract_vector(std::vector<T>& a, const std::vector<T>& b)
{
	typename std::vector<T>::iterator       it = a.begin();
	typename std::vector<T>::const_iterator it2 = b.begin();

	while (it != a.end())
	{
		while (it2 != b.end() && it != a.end())
		{
			if (*it == *it2)
			{
				it = a.erase(it);
				it2 = b.begin();
			}

			else
				++it2;
		}
		if (it != a.end())
			++it;

		it2 = b.begin();
	}
}

AnasaziModel::AnasaziModel(std::string propsFile, int argc, char** argv, boost::mpi::communicator* comm): context(comm) , locationContext(comm)
{
	props = new repast::Properties(propsFile, argc, argv, comm);
	boardSizeX = repast::strToInt(props->getProperty("board.size.x"));
	boardSizeY = repast::strToInt(props->getProperty("board.size.y"));

	initializeRandom(*props, comm);
	repast::Point<double> origin(0,0);
	repast::Point<double> extent(boardSizeX, boardSizeY);
	repast::GridDimensions gd (origin, extent);

	int procX = repast::strToInt(props->getProperty("proc.per.x"));
	int procY = repast::strToInt(props->getProperty("proc.per.y"));
	int bufferSize = repast::strToInt(props->getProperty("grid.buffer"));

	std::vector<int> processDims;
	processDims.push_back(procX);
	processDims.push_back(procY);
	householdSpace = new repast::SharedDiscreteSpace<Household, repast::StrictBorders, repast::SimpleAdder<Household> >("AgentDiscreteSpace",gd,processDims,bufferSize, comm);
	locationSpace = new repast::SharedDiscreteSpace<Location, repast::StrictBorders, repast::SimpleAdder<Location> >("LocationDiscreteSpace",gd,processDims,bufferSize, comm);

	context.addProjection(householdSpace);
	locationContext.addProjection(locationSpace);

	param.startYear = repast::strToInt(props->getProperty("start.year"));
	param.endYear = repast::strToInt(props->getProperty("end.year"));
	param.maxStorageYear = repast::strToInt(props->getProperty("max.store.year"));
	param.maxStorage = repast::strToInt(props->getProperty("max.storage"));
	param.householdBaseNeed = repast::strToInt(props->getProperty("household.baseNeed"));
	param.minFissionAge = repast::strToInt(props->getProperty("min.fission.age"));
	param.maxFissionAge = repast::strToInt(props->getProperty("max.fission.age"));
	param.minDeathAge = repast::strToInt(props->getProperty("min.death.age"));
	param.maxDeathAge = repast::strToInt(props->getProperty("max.death.age"));
	param.maxDistance = repast::strToInt(props->getProperty("max.distance"));
	param.communityRange = repast::strToInt(props->getProperty("community.range"));
	param.communityWeight = repast::strToDouble(props->getProperty("community.weight"));
	param.communityBaseline = repast::strToDouble(props->getProperty("community.baseline"));
	param.penaltyStrength = repast::strToDouble(props->getProperty("penalty.strength"));
	param.communityMaxAdjustment = repast::strToDouble(props->getProperty("community.max.adjustment"));
	param.waterWeight = repast::strToDouble(props->getProperty("water.weight"));
	param.initMinCorn = repast::strToInt(props->getProperty("initial.min.corn"));
	param.initMaxCorn = repast::strToInt(props->getProperty("initial.max.corn"));

	param.annualVariance = repast::strToDouble(props->getProperty("annual.variance"));
	param.spatialVariance = repast::strToDouble(props->getProperty("spatial.variance"));
	param.fertilityProbability = repast::strToDouble(props->getProperty("fertility.prop"));
	param.harvestAdjustment = repast::strToDouble(props->getProperty("harvest.adj"));
	param.maizeStorageRatio = repast::strToDouble(props->getProperty("new.household.ini.maize"));
	param.tensionConstant = repast::strToDouble(props->getProperty("tension.constant"));
	param.deathRad = repast::strToInt(props->getProperty("death.radius"));
	param.deathDecay = repast::strToDouble(props->getProperty("death.decay"));
	param.ageDeathVal = repast::strToDouble(props->getProperty("age.death.val"));
	param.leaveVal = repast::strToDouble(props->getProperty("leave.val"));


	param.migBuffer       = repast::strToInt(props->getProperty("migration.buffer"));
	param.migMaxWitnessed = repast::strToDouble(props->getProperty("migration.max.witnessed"));
	param.migBeta0        = repast::strToDouble(props->getProperty("migration.beta0"));
	param.migBeta1        = repast::strToDouble(props->getProperty("migration.beta1"));
	param.migMax          = repast::strToInt(props->getProperty("migration.max.migrants"));
	param.migMinAge       = repast::strToInt(props->getProperty("migration.min.age"));
	param.migMaxAge       = repast::strToInt(props->getProperty("migration.max.age"));
	param.migMinMaize     = repast::strToInt(props->getProperty("migration.min.maize"));
	param.migMaxMaize     = repast::strToInt(props->getProperty("migration.max.maize"));


	param.migBuffer       = repast::strToInt(props->getProperty("migration.buffer"));
	param.migMaxWitnessed = repast::strToDouble(props->getProperty("migration.max.witnessed"));
	param.migBeta0        = repast::strToDouble(props->getProperty("migration.beta0"));
	param.migBeta1        = repast::strToDouble(props->getProperty("migration.beta1"));
	param.migMax          = repast::strToInt(props->getProperty("migration.max.migrants"));
	param.migMinAge       = repast::strToInt(props->getProperty("migration.min.age"));
	param.migMaxAge       = repast::strToInt(props->getProperty("migration.max.age"));
	param.migMinMaize     = repast::strToInt(props->getProperty("migration.min.maize"));
	param.migMaxMaize     = repast::strToInt(props->getProperty("migration.max.maize"));

	year = param.startYear;
	metricYear = year;
	stopAt = param.endYear - param.startYear + 1;

	//repast::Random* randomSource = repast::Random::instance(); // ???

	fissionGen = new repast::DoubleUniformGenerator(repast::Random::instance()->createUniDoubleGenerator(0,1));
	deathAgeGen = new repast::DoubleUniformGenerator(repast::Random::instance()->createUniDoubleGenerator(param.minDeathAge,param.maxDeathAge));
	yieldGen = new repast::NormalGenerator(repast::Random::instance()->createNormalGenerator(0,param.annualVariance));
	soilGen = new repast::NormalGenerator(repast::Random::instance()->createNormalGenerator(0,param.spatialVariance));
	initAgeGen = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(0,param.minDeathAge));
	initMaizeGen = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(param.initMinCorn,param.initMaxCorn));

	migDrawGen  = new repast::DoubleUniformGenerator(repast::Random::instance()->createUniDoubleGenerator(0,1));
	migAgeGen   = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(param.migMinAge,param.migMaxAge));
	migMaizeGen = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(param.migMinMaize,param.migMaxMaize));
	migXGen     = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(0,boardSizeX-1));
	migYGen     = new repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(0,boardSizeY-1));
	initTensionGen = new repast::DoubleUniformGenerator(repast::Random::instance()->createUniDoubleGenerator(0.5, 1));
	string resultFile = props->getProperty("result.file");
	out.open(resultFile);
	out << "Year,Number-of-Households" << endl;

	const std::string stem = csvStem(resultFile);
	const std::string rank = comm->size() > 1
    	? "-rank" + std::to_string(comm->rank()) : "";

	const std::string migrationFile =
	    props->getProperty("migration.result.file");

	openMetricCsv(migOut,
	    rank.empty() ? migrationFile :
	    csvStem(migrationFile) + rank + ".csv",
	    "Year,Reputation,MigrationProbability,Arrivals,Settled");

    openMetricCsv(communityOut,
        stem + "-community" + rank + ".csv",
        "year,household_id,proximity_score,lifespan_adjustment,"
        "threshold_before,threshold_after");

    openMetricCsv(housingOut,
        stem + "-housing" + rank + ".csv",
        "year,household_id,community_score,water_distance,"
        "housing_score");

    openMetricCsv(tensionOut,
        stem + "-tension" + rank + ".csv",
        "year,household_id,witness_score,need_kg");

    openMetricCsv(reportsOut,
        stem + "-reports" + rank + ".csv",
        "year,household_id,witness_score,maize_kg,"
        "positive_report,last_harvest_kg,current_harvest_kg");

    openMetricCsv(deathsOut,
        stem + "-deaths" + rank + ".csv",
        "year,household_id,age_at_death,phase,"
        "death_age_threshold");

}

AnasaziModel::~AnasaziModel()
{
	delete props;
	out.close();
	migOut.close();
}

void AnasaziModel::initAgents()
{
	int rank = repast::RepastProcess::instance()->rank();

	int LocationID = 0;
	for(int i=0; i<boardSizeX; i++ )
	{
		for(int j=0; j<boardSizeY; j++)
		{
			repast::AgentId id(LocationID, rank, 1);
			Location* agent = new Location(id, soilGen->next());
			locationContext.addAgent(agent);
			locationSpace->moveTo(id, repast::Point<int>(i, j));
			LocationID++;
		}
	}

	readCsvMap();
	readCsvWater();
	readCsvPdsi();
	readCsvHydro();
	int noOfAgents  = repast::strToInt(props->getProperty("count.of.agents"));
	repast::IntUniformGenerator xGen = repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(0,boardSizeX-1));
	repast::IntUniformGenerator yGen = repast::IntUniformGenerator(repast::Random::instance()->createUniIntGenerator(0,boardSizeY-1));
	for(int i=0; i<noOfAgents; i++)
	{
		repast::AgentId id(houseID, rank, 2);
		int initAge = initAgeGen->next();
		int mStorage = initMaizeGen->next();
		float tFact = initTensionGen->next();
		Household* agent = new Household(id, initAge, deathAgeGen->next(), mStorage, tFact, 0); // 0 means 0 deaths
		context.addAgent(agent);

		bool houseNotFound = true;
		do {
			int x = xGen.next();
			int y = yGen.next();
			repast::Point<int> locationRepast(x,y);
			Location* randomLocation = locationSpace->getObjectAt(locationRepast);
			if(randomLocation->getState() != 2) {  // as long is not a field (it could be empty or the residence of another household)
				householdSpace->moveTo(id, locationRepast);
				randomLocation->setState(1);
				houseNotFound = false;
			}
		} while(houseNotFound);

		houseID++;
	}

	updateLocationProperties();

	repast::SharedContext<Household>::const_iterator local_agents_iter = context.begin();
	repast::SharedContext<Household>::const_iterator local_agents_end = context.end();

	while(local_agents_iter != local_agents_end)
	{
		Household* household = (&**local_agents_iter);
		if(household->death())
		{
			recordNaturalDeath(*household, "initialization");
			repast::AgentId id = household->getId();
			local_agents_iter++;

			std::vector<int> houseIntLocation;
			householdSpace->getLocation(id, houseIntLocation);

			std::vector<Location*> locationList;
			if(!houseIntLocation.empty())
			{
				Location* householdLocation = locationSpace->getObjectAt(repast::Point<int>(houseIntLocation));
				householdLocation->setState(0);  // set the household residence to empty
			}
			context.removeAgent(id);
		}
		else
		{
			local_agents_iter++;
			fieldSearch(household);
		}
	}
}

void AnasaziModel::doPerTick()
{
	updateLocationProperties();
	writeOutputToFile();
	metricYear = year;
	year++;
	updateHouseholdProperties();
	migrationStep();
	communityOut.flush();
	housingOut.flush();
	tensionOut.flush();
	reportsOut.flush();
	deathsOut.flush();
}

void AnasaziModel::initSchedule(repast::ScheduleRunner& runner)
{
	runner.scheduleEvent(1, 1, repast::Schedule::FunctorPtr(new repast::MethodFunctor<AnasaziModel> (this, &AnasaziModel::doPerTick)));
	runner.scheduleStop(stopAt);
}

void AnasaziModel::readCsvMap()
{
	int x,y,z , mz;
	string zone, maizeZone, temp;

	std::ifstream file ("data/map.csv");//define file object and open map.csv
	file.ignore(500,'\n');//Ignore first line

	while(1)//read until end of file
	{
		getline(file,temp,',');
		if(!temp.empty())
		{
			x = repast::strToInt(temp); //Read until ',' and convert to int & store in x
			getline(file,temp,',');
			y = repast::strToInt(temp); //Read until ',' and convert to int & store in y
			getline(file,temp,','); //colour
			getline(file,zone,',');// read until ',' and store into zone
			getline(file,maizeZone,'\n');// read until next line and store into maizeZone
			if(zone == "\"Empty\"")
			{
				z = 0;
			}
			else if(zone == "\"Natural\"")
			{
				z = 1;
			}
			else if(zone == "\"Kinbiko\"")
			{
				z = 2;
			}
			else if(zone == "\"Uplands\"")
			{
				z = 3;
			}
			else if(zone == "\"North\"")
			{
				z = 4;
			}
			else if(zone == "\"General\"")
			{
				z = 5;
			}
			else if(zone == "\"North Dunes\"")
			{
				z = 6;
			}
			else if(zone == "\"Mid Dunes\"")
			{
				z = 7;
			}
			else if(zone == "\"Mid\"")
			{
				z = 8;
			}
			else
			{
				z = 99;
			}

			if(maizeZone.find("Empty") != std::string::npos)
			{
				mz = 0;
			}
			else if(maizeZone.find("No_Yield") != std::string::npos)
			{
				mz = 1;
			}
			else if(maizeZone.find("Yield_1") != std::string::npos)
			{
				mz = 2;
			}
			else if(maizeZone.find("Yield_2") != std::string::npos)
			{
				mz = 3;
			}
			else if(maizeZone.find("Yield_3") != std::string::npos)
			{
				mz = 4;
			}
			else if(maizeZone.find("Sand_dune") != std::string::npos)
			{
				mz = 5;
			}
			else
			{
				mz = 99;
			}
			std::vector<Location*> locationList;
			locationSpace->getObjectsAt(repast::Point<int>(x, y), locationList);
			locationList[0]->setZones(z,mz);
		}
		else{
			goto endloop;
		}
	}
	endloop: ;
}

void AnasaziModel::readCsvWater()
{
	//read "type","start date","end date","x","y"
	int type, startYear, endYear, x, y;
	string temp;

	std::ifstream file ("data/water.csv");//define file object and open water.csv
	file.ignore(500,'\n');//Ignore first line
	while(1)//read until end of file
	{
		getline(file,temp,',');
		if(!temp.empty())
		{
			getline(file,temp,',');
			getline(file,temp,',');
			getline(file,temp,',');
			type = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			startYear = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			endYear = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			x = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,'\n');
			y = repast::strToInt(temp); //Read until ',' and convert to int

			std::vector<Location*> locationList;
			locationSpace->getObjectsAt(repast::Point<int>(x, y), locationList);
			locationList[0]->addWaterSource(type,startYear, endYear);
			//locationList[0]->checkWater(existStreams, existAlluvium, x, y, year);
		}
		else
		{
			goto endloop;
		}
	}
	endloop: ;
}

void AnasaziModel::readCsvPdsi()
{
	//read "year","general","north","mid","natural","upland","kinbiko"
	int i=0;
	string temp;

	std::ifstream file ("data/pdsi.csv");//define file object and open pdsi.csv
	file.ignore(500,'\n');//Ignore first line

	while(1)//read until end of file
	{
		getline(file,temp,',');
		if(!temp.empty())
		{
			pdsi[i].year = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			pdsi[i].pdsiGeneral = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			pdsi[i].pdsiNorth = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			pdsi[i].pdsiMid = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			pdsi[i].pdsiNatural = repast::strToDouble(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			pdsi[i].pdsiUpland = repast::strToDouble(temp); //Read until ',' and convert to int
			getline(file,temp,'\n');
			pdsi[i].pdsiKinbiko = repast::strToDouble(temp); //Read until ',' and convert to double
			i++;
		}
		else{
			goto endloop;
		}
	}
	endloop: ;
}

void AnasaziModel::readCsvHydro()
{
	//read "year","general","north","mid","natural","upland","kinbiko"
	string temp;
	int i =0;

	std::ifstream file ("data/hydro.csv");//define file object and open hydro.csv
	file.ignore(500,'\n');//Ignore first line

	while(1)//read until end of file
	{
		getline(file,temp,',');
		if(!temp.empty())
		{
			hydro[i].year = repast::strToInt(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			hydro[i].hydroGeneral = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			hydro[i].hydroNorth = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			hydro[i].hydroMid = repast::strToDouble(temp); //Read until ',' and convert to double
			getline(file,temp,',');
			hydro[i].hydroNatural = repast::strToDouble(temp); //Read until ',' and convert to int
			getline(file,temp,',');
			hydro[i].hydroUpland = repast::strToDouble(temp); //Read until ',' and convert to int
			getline(file,temp,'\n');
			hydro[i].hydroKinbiko = repast::strToDouble(temp); //Read until ',' and convert to double
			i++;
		}
		else
		{
			goto endloop;
		}
	}
	endloop: ;
}

int AnasaziModel::yieldFromPdsi(int zone, int maizeZone)
{
	int pdsiValue, row, col;
	switch(zone)
	{
		case 1:
			pdsiValue = pdsi[year-param.startYear].pdsiNatural;
			break;
		case 2:
			pdsiValue = pdsi[year-param.startYear].pdsiKinbiko;
			break;
		case 3:
			pdsiValue = pdsi[year-param.startYear].pdsiUpland;
			break;
		case 4:
		case 6:
			pdsiValue = pdsi[year-param.startYear].pdsiNorth;
			break;
		case 5:
			pdsiValue = pdsi[year-param.startYear].pdsiGeneral;
			break;
		case 7:
		case 8:
			pdsiValue = pdsi[year-param.startYear].pdsiMid;
			break;
		default:
			return 0;
	}

	/* Rows of pdsi table*/
	if(pdsiValue < -3)
	{
		row = 0;
	}
	else if(pdsiValue >= -3 && pdsiValue < -1)
	{
		row = 1;
	}
	else if(pdsiValue >= -1 && pdsiValue < 1)
	{
		row = 2;
	}
	else if(pdsiValue >= 1 && pdsiValue < 3)
	{
		row = 3;
	}
	else if(pdsiValue >= 3)
	{
		row = 4;
	}
	else
	{
		return 0;
	}

	/* Col of pdsi table*/
	if(maizeZone >= 2)
	{
		col = maizeZone - 2;
	}
	else
	{
		return 0;
	}

	return yieldLevels[row][col];
}

double AnasaziModel::hydroLevel(int zone)
{
	switch(zone)
	{
		case 1:
			return hydro[year-param.startYear].hydroNatural;
		case 2:
			return hydro[year-param.startYear].hydroKinbiko;
		case 3:
			return hydro[year-param.startYear].hydroUpland;
		case 4:
		case 6:
			return hydro[year-param.startYear].hydroNorth;
		case 5:
			return hydro[year-param.startYear].hydroGeneral;
		case 7:
		case 8:
			return hydro[year-param.startYear].hydroMid;
		default:
			return 0;
	}
}

void AnasaziModel::checkWaterConditions()
{
	if ((year >= 280 && year < 360) or (year >= 800 && year < 930) or (year >= 1300 && year < 1450))
	{
		existStreams = true;
	}
	else
	{
		existStreams = false;
	}

	if (((year >= 420) && (year < 560)) or ((year >= 630) && (year < 680)) or	((year >= 980) && (year < 1120)) or ((year >= 1180) && (year < 1230)))
	{
		existAlluvium = true;
	}
	else
	{
		existAlluvium = false;
	}
}

void AnasaziModel::writeOutputToFile()
{
	out << year << "," <<  context.size() << std::endl;
}

void  AnasaziModel::updateLocationProperties()
{
	checkWaterConditions();
	int x = 0;
	for(int i=0; i<boardSizeX; i++ )
	{
		for(int j=0; j<boardSizeY; j++)
		{
			std::vector<Location*> locationList;
			locationSpace->getObjectsAt(repast::Point<int>(i, j), locationList);
			locationList[0]->checkWater(existStreams,existAlluvium, i, j, year);
			int mz = locationList[0]->getMaizeZone();
			int z = locationList[0]->getZone();
			int y = yieldFromPdsi(z,mz);
			locationList[0]->calculateYield(y, param.harvestAdjustment, yieldGen->next());
		}
	}
}

void AnasaziModel::recordNaturalDeath(
    const Household& household, const char* phase)
{
    deathsOut << metricYear << ','
              << household.getId().id() << ','
              << household.getAge() << ','
              << phase << ','
              << household.getDeathAge() << '\n';
}

void AnasaziModel::updateHouseholdProperties()
{
	int noOfAgents = context.size();
	if (noOfAgents < 1)
		return;
    std::vector<Household*> agents;
    context.selectAgents(repast::SharedContext<Household>::LOCAL, noOfAgents, agents);
    std::vector<Household*>::iterator it = agents.begin();
    while(it != agents.end()) {
        Household* household;
        household = (*it);
		household->writeOutputToFile(year);

		//community penalty calculation
		double currentDeathAge = household->getDeathAge();

		std::vector<int> houseLocation;
		householdSpace->getLocation(household->getId(), houseLocation);
		std::vector<Location*> communityMembers;
		repast::Moore2DGridQuery<Location> moore2DQuery(locationSpace);

		moore2DQuery.query(houseLocation, param.communityRange, true, communityMembers);

		double proximityScore = 0;

		for (std::vector<Location*>::iterator it = communityMembers.begin();
		     it != communityMembers.end(); ++it)
		{
		    Location* neighbour = *it;
		
		    if (neighbour->getState() != 1)
		        continue;
		
		
		    std::vector<int> neighbourLocation;
			locationSpace->getLocation(neighbour->getId(), neighbourLocation);
			
			double distance = sqrt(
			    pow(houseLocation[0] - neighbourLocation[0], 2) +
			    pow(houseLocation[1] - neighbourLocation[1], 2)
			);

			if (distance == 0)
				continue;   // own cell: exclude the household itself
			
			double neighbourProximity = sqrt(2 * pow(param.communityRange, 2)) - distance;
			
			proximityScore += neighbourProximity;
		}
		
		
		double communityPenalty = (proximityScore - param.communityBaseline)*param.penaltyStrength;
		if (communityPenalty >  param.communityMaxAdjustment) communityPenalty =  param.communityMaxAdjustment;
		if (communityPenalty < -param.communityMaxAdjustment) communityPenalty = -param.communityMaxAdjustment;
		household->setDeathAge(household->getBaseDeathAge() + communityPenalty);
		communityOut << metricYear << ','
             << household->getId().id() << ','
             << proximityScore << ','
             << communityPenalty << ','
             << currentDeathAge << ','
             << household->getDeathAge() << '\n';
		
        if(household->death()) 
        {
			recordNaturalDeath(*household, "annual");
			radiusDeath(household, param.ageDeathVal); //old age only
			removeHousehold(household); 
        }
            

			
        else
        {
			
			//float needs = checkDeath(household); DEPRECATED
			float needs = household->calculateNeeds(param.householdBaseNeed, param.tensionConstant);
            if(household->fission(param.minFissionAge,param.maxFissionAge, fissionGen->next(), param.fertilityProbability))
            {
                int rank = repast::RepastProcess::instance()->rank();
                repast::AgentId id(houseID, rank, 2);
                int mStorage = household->splitMaizeStored(param.maizeStorageRatio);
				float tFact = initTensionGen->next();
				float deaths = household->getDeaths();
                Household* newAgent = new Household(id, 0, deathAgeGen->next(), mStorage, tFact, deaths);
                context.addAgent(newAgent);

                std::vector<int> loc;
                householdSpace->getLocation(household->getId(), loc);
                householdSpace->moveTo(id, repast::Point<int>(loc[0], loc[1]));
                fieldSearch(newAgent);
                houseID++;
            }

            bool fieldFound = true;
            if(!(household->checkMaize(needs))) // will require new need
            {
                fieldFound = fieldSearch(household);
            }
            if(fieldFound)
            {
                float needs = household->calculateNeeds(param.householdBaseNeed, param.tensionConstant);
				
		tensionOut << metricYear << ','
           << household->getId().id() << ','
           << household->getDeaths() << ','
           << needs << '\n';
		
		household->nextYear(needs, param.maxStorage);
            }
            
        }
		household->grieve(param.deathDecay); // sets witnessedDeaths back by one
        it++;
    }
}

bool AnasaziModel::fieldSearch(Household* household)
{
	/******** Choose Field ********/
	std::vector<int> houseIntLocation;
	householdSpace->getLocation(household->getId(), houseIntLocation);
	repast::Point<int> center(houseIntLocation);

	std::vector<Location*> neighbouringLocations;
	std::vector<Location*> checkedLocations;
	repast::Moore2DGridQuery<Location> moore2DQuery(locationSpace);

	int maxRangeX = std::max(std::abs(houseIntLocation[0] - boardSizeX), houseIntLocation[0]);
	int maxRangeY = std::max(std::abs(houseIntLocation[1] - boardSizeY), houseIntLocation[1]);
	int maxRange = std::max(maxRangeX, maxRangeY);

	int range = 1;
	while(1)
	{
		moore2DQuery.query(houseIntLocation, range, false, neighbouringLocations);

		for (std::vector<Location*>::iterator it = neighbouringLocations.begin() ; it != neighbouringLocations.end(); ++it)
		{
			Location* tempLoc = (&**it);
			if (std::find(checkedLocations.begin(), checkedLocations.end(), tempLoc) != checkedLocations.end())
			{
				continue;
			}
			checkedLocations.push_back(tempLoc);

			if(tempLoc->getState() == 0)
			{
				float needs = household->calculateNeeds(param.householdBaseNeed, param.tensionConstant);
				if(tempLoc->getExpectedYield() >= needs)
				{
					std::vector<int> loc;
					
					locationSpace->getLocation(tempLoc->getId(), loc);
					household->chooseField(tempLoc);
					goto EndOfLoop;
				}
			}
		}
		neighbouringLocations.clear();
		range++;
		if(range > maxRange)
		{
			radiusDeath(household, param.leaveVal);
			removeHousehold(household);
			return false;
		}
	}
	EndOfLoop:
	if(range >= 10)
	{
		return relocateHousehold(household);
	}
	else
	{
		return true;
	}
}

void AnasaziModel::removeHousehold(Household* household)
{
	repast::AgentId id = household->getId();

	std::vector<int> houseIntLocation;
	householdSpace->getLocation(id, houseIntLocation);

	std::vector<Household*> householdList;
	if(!houseIntLocation.empty())
	{
		Location* householdLocation = locationSpace->getObjectAt(repast::Point<int>(houseIntLocation));
		householdSpace->getObjectsAt(repast::Point<int>(houseIntLocation), householdList);
		if(householdList.size() == 1)
		{
			householdLocation->setState(0);  // set the state to empty if there is only one household in this location
		}
		if(household->getAssignedField()!= NULL)
		{
			std::vector<int> fieldIntLocation;
			locationSpace->getLocation(household->getAssignedField()->getId(), fieldIntLocation);
			Location* fieldLocation = locationSpace->getObjectAt(repast::Point<int>(fieldIntLocation));
			fieldLocation->setState(0);
		}
	}

	context.removeAgent(id);
}

bool AnasaziModel::relocateHousehold(Household* household)
{
	std::vector<Location*> fieldNeighbouringLocations;
	std::vector<Location*> suitableHouseholdLocations;
	std::vector<Location*> waterSources;

	std::vector<int> fieldIntLocation, houseIntLocation;
	// get the location of the field and household
	locationSpace->getLocation(household->getAssignedField()->getId(), fieldIntLocation);
	householdSpace->getLocation(household->getId(), houseIntLocation);

	Location* householdLocation = locationSpace->getObjectAt(repast::Point<int>(houseIntLocation));

	int maxRangeX = std::max(std::abs(fieldIntLocation[0] - boardSizeX), fieldIntLocation[0]);
	int maxRangeY = std::max(std::abs(fieldIntLocation[1] - boardSizeY), fieldIntLocation[1]);
	int maxRange = std::max(maxRangeX, maxRangeY);

	repast::Moore2DGridQuery<Location> moore2DQuery(locationSpace);
	int range = floor(param.maxDistance/100);
	int i = 1;
	bool conditionC = true;

	std::vector<Location*> checkedHouseLocations;

	//get all !Field with 1km
	LocationSearch:
		moore2DQuery.query(fieldIntLocation, range*i, false, fieldNeighbouringLocations);
		for (std::vector<Location*>::iterator it = fieldNeighbouringLocations.begin() ; it != fieldNeighbouringLocations.end(); ++it)
		{
			Location* tempHouseLoc = (&**it);
			if (std::find(checkedHouseLocations.begin(), checkedHouseLocations.end(), tempHouseLoc) != checkedHouseLocations.end())
			{
				continue;
			}
			checkedHouseLocations.push_back(tempHouseLoc);

			if(tempHouseLoc->getState() != 2)
			{
				if(householdLocation->getExpectedYield() < tempHouseLoc->getExpectedYield() && conditionC == true)
				{
					suitableHouseholdLocations.push_back(tempHouseLoc);
				}
				if(tempHouseLoc->getWater())
				{
					waterSources.push_back(tempHouseLoc);
				}
			}
		}
		fieldNeighbouringLocations.clear();
		if(suitableHouseholdLocations.size() == 0 || waterSources.size() == 0)
		{
			if(conditionC == true)
			{
				conditionC = false;
			}
			else
			{
				conditionC = true;
				i++;
				if(range*i > maxRange)
				{
					removeHousehold(household);
					return false;
				}
			}
			goto LocationSearch;
		}
		else if(suitableHouseholdLocations.size() == 1)
		{
			std::vector<int> futureHouseIntLocation;
			locationSpace->getLocation(suitableHouseholdLocations[0]->getId(), futureHouseIntLocation);
			householdSpace->moveTo(household->getId(),repast::Point<int>(futureHouseIntLocation));
			return true;
		}
		else	//if multiple candidates available
		{
			std::vector<int> point1, point2, point3;
			//std::vector<double> minDistances;
			std::vector<Location*> communityMembers;
			struct HousingScore {
			 double community;
   			 double waterDistance;
  			  double total;
		};

std::vector<HousingScore> candidateScores;
			for (std::vector<Location*>::iterator it1 = suitableHouseholdLocations.begin(); it1 != suitableHouseholdLocations.end(); ++it1)	//repeats for all candidates
			{
				locationSpace->getLocation((&**it1)->getId(), point1);
				std::vector<double> distances;
				for (std::vector<Location*>::iterator it2 = waterSources.begin(); it2 != waterSources.end(); ++it2)	//get proximity to water
				{
					locationSpace->getLocation((&**it2)->getId(), point2);
					double distance = sqrt(pow((point1[0]-point2[0]), 2) + pow((point1[1]-point2[1]), 2));
					distances.push_back(distance);
				}
				//minDistances.push_back(*std::min_element(distances.begin(), distances.end()));
				double minDistance = *std::min_element(distances.begin(), distances.end());

				communityMembers.clear();
				moore2DQuery.query(point1, param.communityRange, true, communityMembers);	//search for households within the community range of the candidate
				
				double communityScore = 0;
				for (std::vector<Location*>::iterator it3 = communityMembers.begin(); it3 != communityMembers.end(); ++it3)
				{
				    if ((&**it3)->getState() != 1)	//exclude non-household squares
				    {
				        continue;
				    }
					if ((&**it3)->getId() == household->getId())	//exclude the household being moved
					{
					    continue;
					}
					locationSpace->getLocation((&**it3)->getId(), point3);
					double proximityScore = sqrt(2*pow(param.communityRange, 2)) - sqrt(pow((point1[0]-point3[0]), 2) + pow((point1[1]-point3[1]), 2));
					communityScore = communityScore + proximityScore;	//cumulatively add proximity scores into total
				}
				//candidateScores.push_back(param.communityWeight*communityScore - param.waterWeight*minDistance);
			const double total =
    param.communityWeight * communityScore
    - param.waterWeight * minDistance;

candidateScores.push_back({
    communityScore, minDistance, total
});
				}

			// Select the household location with the best cadidate score
			//int bestCandidateIndex = std::max_element(candidateScores.begin(), candidateScores.end()) - candidateScores.begin();
			const auto best = std::max_element(
			 candidateScores.begin(),
			    candidateScores.end(),
			    [](const HousingScore& first,
			       const HousingScore& second) {
		        return first.total < second.total;
			    });

			const auto bestCandidateIndex =
			    best - candidateScores.begin();
			
			std::vector<int> futureHouseIntLocation;
			locationSpace->getLocation(suitableHouseholdLocations[bestCandidateIndex]->getId(),futureHouseIntLocation);
			householdSpace->moveTo(household->getId(),repast::Point<int>(futureHouseIntLocation));
			housingOut << metricYear << ','
           << household->getId().id() << ','
           << best->community << ','
           << best->waterDistance << ','
           << best->total << '\n';

			return true;
		}
}

double AnasaziModel::calculateReputation()
{
	int N = context.size();
	if (N < 1) return 0.0;						// Empty Valley (R = 0)

	std::vector<Household*> agents;
	context.selectAgents(repast::SharedContext<Household>::LOCAL, N, agents);

	int positive = 0;
	for (std::vector<Household*>::iterator it = agents.begin(); it != agents.end(); ++it)
	{
		Household* household = *it;

const bool report = household->speaksPositively(
    param.migBuffer, param.migMaxWitnessed);

reportsOut << metricYear << ','
           << household->getId().id() << ','
           << household->getDeaths() << ','
           << household->getMaizeStorage() << ','
           << static_cast<int>(report) << ','
           << household->getLastHarvest() << ','
           << household->getCurrentHarvest() << '\n';

if (report)
    positive++;
	}
	return (double)positive / N; 					// Share reporting 1
}

double AnasaziModel::migrationProbability(double R)
{
	return 1.0 / (1.0 + exp(-(param.migBeta0 + param.migBeta1 * R)));
}

bool AnasaziModel::addNewcomer()
{
	int rank = repast::RepastProcess::instance()->rank();
	repast::AgentId id(houseID, rank, 2);
	houseID++;

	int age      = migAgeGen->next();     // a_k
	int deathAge = deathAgeGen->next();   // d_k (same range as everyone)
	int maize    = migMaizeGen->next();   // S_k

	float tFact = initTensionGen->next();
	Household* newcomer = new Household(id, age, deathAge, maize, tFact, 0);
	context.addAgent(newcomer);

	// L_k^0: random cell that is not a field
	bool placed = false;
	while (!placed)
	{
		repast::Point<int> cell(migXGen->next(), migYGen->next());
		Location* loc = locationSpace->getObjectAt(cell);
		if (loc->getState() != 2)          // 2 = field
		{
			householdSpace->moveTo(id, cell);
			loc->setState(1);              // 1 = household
			placed = true;
		}
	}

	return fieldSearch(newcomer);   // existing rule (removes agent if no field found)
}

void AnasaziModel::migrationStep()
{
	double R = 0.0, p = 0.0;
	int arrivals = 0, settled = 0;

	if (context.size() > 0)
	{
		R = calculateReputation();               // before anyone arrives
		p = migrationProbability(R);

		for (int k = 0; k < param.migMax; k++)   // each potential migrant
		{
			if (migDrawGen->next() <= p)        // u_k(t) <= P_mig(t)
			{
				arrivals++;
				if (addNewcomer()) settled++;
			}
		}
	}

	migOut << metricYear << "," << R << "," << p << "," << arrivals << "," << settled << std::endl;
}

void AnasaziModel::radiusDeath(Household* household, double value)
{
    std::vector<int> houseIntLocation;
    householdSpace->getLocation(household->getId(), houseIntLocation);

    if (houseIntLocation.empty())
    {
        return;
    }

    repast::Point<int> center(houseIntLocation);

    std::vector<Location*> neighbouringLocations;
    std::vector<Location*> checkedLocations;
    repast::Moore2DGridQuery<Location> moore2DQuery(locationSpace);

    int maxRange = param.deathRad; 
    int range = 1;

    while(range <= maxRange)
    {
        neighbouringLocations.clear();
        moore2DQuery.query(houseIntLocation, range, false, neighbouringLocations);

        for (auto it = neighbouringLocations.begin(); it != neighbouringLocations.end(); ++it)
        {
            Location* loc = *it;
            if (loc == nullptr)
            {
                continue;
            }

            if (std::find(checkedLocations.begin(), checkedLocations.end(), loc) != checkedLocations.end())
            {
                continue;
            }
            checkedLocations.push_back(loc);

            std::vector<int> locCoords;
            locationSpace->getLocation(loc->getId(), locCoords);
            
            if (locCoords.empty())
            {
                continue;
            }

            repast::Point<int> currentPoint(locCoords);

            std::vector<Household*> householdList;
            householdSpace->getObjectsAt(currentPoint, householdList);

            for (Household* tempHouse : householdList)
            {
                if (tempHouse != nullptr)
                {
                    tempHouse->witnessDeath(value);
                }
            }
        }
        
        range++; 
    }
}

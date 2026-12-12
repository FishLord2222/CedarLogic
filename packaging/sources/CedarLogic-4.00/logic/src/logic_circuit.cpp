/*****************************************************************************
   Project: CEDAR Logic Simulator
   Copyright 2006 Cedarville University, Benjamin Sprague,
                     Matt Lewellyn, and David Knierim
   All rights reserved.
   For license information see license.txt included with distribution.   
*****************************************************************************/

// logic_circuit.cpp: implementation of the Circuit class.
//
//////////////////////////////////////////////////////////////////////

#include "logic_circuit.h"
#include <iostream>
#include <algorithm>
#include <stack>
#include <iterator>

#ifndef _PRODUCTION_
ofstream* logiclog;
#endif



Circuit::Circuit()
{
	// Set time to begin starting:
	systemTime = 0;
	
	// Set the initial ID values:
	gateIDCount = 0;
	wireIDCount = 0;
	juncIDCount = 0;
	
#ifndef _PRODUCTION_
	logiclog = new ofstream( "corelog.log");
#endif
}

Circuit::~Circuit()
{
	destroying = true;
	TopologyEdit edit(*this);
	// Cause all of the gates to destroy themselves
	// before the Circuit gets destroyed, or any other
	// objects are removed:
	// (This is needed so that if their destructors call
	// any Circuit methods, they won't crash.)

	gateList.clear();

#ifndef _PRODUCTION_
	delete logiclog;
	logiclog = nullptr;
#endif
}

// **************** The visible interface of the circuit ********************



void Circuit::stepOnlyGates(){
	// Update the gates that have been connected or disconnected or had a 
	// parameter change within the last call to step() so that they can
	// recalculate correctly:
	ID_SET< IDType >::iterator updateGate = gateUpdateList.begin();
	while( updateGate != gateUpdateList.end() ) {
		// An id here can outlive its gate: this list is filled when a gate is
		// connected or has a parameter set, and drained here, so a gate deleted
		// in between leaves its id behind. Skip it. Indexing gateList instead
		// would invent a null gate and call a method on it, which is the crash
		// this loop used to produce.
		if( GATE_PTR gate = getGate( *updateGate ) ) {
			gate->updateGate( *updateGate, this );
		}
		updateGate++;
	}
	gateUpdateList.clear();
}
//End of Edit*****************************


void Circuit::refreshWireStates() {
	flushTopologyEdits();
	// Use the same junction-group/state resolution as step(), but only for
	// pending structural changes. Timed driver and clock events stay queued.
	ID_SET<IDType> pending;
	pending.swap(wireUpdateList);
	ID_SET<IDType> done;
	for (auto id : pending) {
		if (!wireList.count(id) || done.count(id)) continue;
		auto groupIDs = cachedJunctionGroup(id);
		std::vector<WIRE_PTR> group;
		group.reserve(groupIDs->size());
		for (auto member : *groupIDs) group.push_back(getWire(member));
		auto state = Wire::resolveState(group);
		for (auto wire : group) {
			wire->forceState(state);
			auto affected = wire->getOutputGates();
			gateUpdateList.insert(affected.begin(), affected.end());
		}
		done.insert(groupIDs->begin(), groupIDs->end());
	}
}

void Circuit::step(ID_SET< IDType > *changedWires)
{
	flushTopologyEdits();
	// NOTE: Should activate the polled gates here:
	// Basically just loop through the things in polledGates and call updateGate() on them.
	ID_SET< IDType >::iterator gateToPoll = polledGates.begin();
	while (gateToPoll != polledGates.end()) {
		// Same reasoning as stepOnlyGates: resolve, do not index.
		if (GATE_PTR gate = getGate(*gateToPoll)) {
			gate->updateGate(*gateToPoll, this);
		}
		gateToPoll++;
	}

	stepOnlyGates();

	int processedEvents = 0;
	static const int MAX_EVENTS_PER_STEP = 10000;
	Event myEvent;
	if (!eventQueue.empty()) myEvent = eventQueue.top();
	while (!eventQueue.empty() && (myEvent.eventTime <= systemTime)
	       && processedEvents < MAX_EVENTS_PER_STEP) {
		// Pop the event off of the event queue:
		eventQueue.pop();

		// If the event is a junction event, handle it as a junction:
		if (myEvent.isJunctionEvent) {
			// Handle the junction event:
			setJunctionState(myEvent.junctionID, myEvent.newJunctionState);

			// Also adds all of the wires hooked up to this junction to
			// the "wireUpdateList" list.
			// (Handled inside of a setJunctionState() method, to allow
			// it to be called from outside of an event handle - for zero delay.)
		}
		else {
			// Else, make the event happen to the wire.
			// A queued event can outlive its wire: deleteWire never filters the
			// queue, and disconnectGateOutput's filter is skipped when the wire
			// has already gone. Resolve rather than index, or the miss invents a
			// null wire and calls a method on it. The event is already popped,
			// so dropping it here is the whole correction.
			WIRE_PTR myWire = getWire(myEvent.wireID);
			if (myWire != nullptr) {
				myWire->setInputState(myEvent.gateID, myEvent.gateOutputID, myEvent.newState);

				// Insert all attached wires into the changed wires list:
				auto wireGroup = cachedJunctionGroup(myEvent.wireID);
				changedWires->insert(wireGroup->begin(), wireGroup->end());
			}
		}

		// Look at the next thing in the list:
		if (!eventQueue.empty()) myEvent = eventQueue.top();

		processedEvents++;
	}

	// If we hit the event limit, drain remaining events at this timestep
	// to prevent unbounded accumulation across steps.
	if (processedEvents >= MAX_EVENTS_PER_STEP) {
		while (!eventQueue.empty()) {
			Event staleEvent = eventQueue.top();
			if (staleEvent.eventTime > systemTime) break;
			eventQueue.pop();
		}
	}

	// Insert the wires that have been disconnected (or were part of a junction that changed) within
	// the last call to step() so that they will be properly updated:
	changedWires->insert(wireUpdateList.begin(), wireUpdateList.end());
	wireUpdateList.clear();	// Empty the wireUpdateList, since we are handling the updates.


	// Calculate the new wire states, and make a list of affected gates:
	ID_SET< IDType > changedGates;
    struct Resolution {
        std::vector<WIRE_PTR> wires;
        StateType state = UNKNOWN;
    };
    std::vector<Resolution> nets;
    ID_SET<IDType> doneWires;
    size_t work = 0;
    for (auto id : *changedWires) {
        if (!getWire(id) || doneWires.count(id)) continue;
        auto group = cachedJunctionGroup(id);
        Resolution net;
        net.wires.reserve(group->size());
        for (auto member : *group) {
            auto wire = getWire(member);
            net.wires.push_back(wire);
            work += wire->inputCount();
        }
        doneWires.insert(group->begin(), group->end());
        nets.push_back(std::move(net));
    }
    // Only independent, read-only reductions run in parallel. Events, topology,
    // state commits, gate evaluation and parameter updates retain serial order.
    // At least 16K driving-input visits per participant amortize wakeup overhead.
    // Passive wire count is deliberately excluded: measured sparse-net jobs
    // lose more to wakeup/cache traffic than they gain from parallel reduction.
    static const unsigned hostThreads = std::thread::hardware_concurrency();
    unsigned limit = maxSimulationThreads ? maxSimulationThreads : hostThreads;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    limit = 1;
#endif
    limit = std::max(1u, std::min(4u, limit));
    unsigned threads = static_cast<unsigned>(std::min<size_t>(limit, std::min(nets.size(), work/16384)));
    lastResolutionThreads = 1;
    auto resolve = [&](size_t i) { nets[i].state = Wire::resolveState(nets[i].wires); };
    if (threads > 1) {
        if (!resolutionWorkers) resolutionWorkers.reset(new LogicParallel);
        lastResolutionThreads = resolutionWorkers->run(nets.size(), threads, resolve);
    } else {
        for (size_t i=0; i<nets.size(); ++i) resolve(i);
    }
    for (const auto &net : nets)
        for (const auto &wire : net.wires) wire->forceState(net.state);
    // Preserve the original changed-wire notification and affected-gate set.
    for (auto id : *changedWires) {
        auto wire = getWire(id);
        if (!wire) continue;
        auto affected = wire->getOutputGates();
        changedGates.insert(affected.begin(), affected.end());
    }

	// Update the gate's states and post the events from the gates:
	ID_SET< IDType >::iterator changedGatesIterator = changedGates.begin();


	// Update all of the gates and retrieve the events from them:
	while (changedGatesIterator != changedGates.end()) {
		// Gathered from the wires' output lists, which are not always pruned
		// when a gate goes away. Same hazard as stepOnlyGates.
		GATE_PTR myGate = getGate(*changedGatesIterator);
		if (myGate == nullptr) { changedGatesIterator++; continue; }

		myGate->updateGate(*changedGatesIterator, this);

		changedGatesIterator++;
	}

	// Increment the system timer, because this timestep is complete:
	systemTime++;

}

IDType Circuit::newGate(const string &type, IDType gateID ) {
	IDType thisGateID;

	if( gateID == ID_NONE ) {
		// If no ID is specified for the new gate, then generate one:
		thisGateID = gateIDCount;
		gateIDCount++;
	} else {
		// Otherwise use the one given and make sure that the ID is not
		// ever re-used for a generated ID:
		thisGateID = gateID;
		gateIDCount = max(gateID + 1, gateIDCount);
	}

	// If the gate isn't already created, then make it:
	if( gateList.find(thisGateID)== gateList.end() ) {

		// Build the gate from the registry (defined in logic_gate.cpp):
		auto it = gateRegistry().find(type);
		if( it != gateRegistry().end() ) {
			gateList[thisGateID] = it->second.create(this);
			if( it->second.polled ) polledGates.insert(thisGateID);
		} else {
			WARNING( "Circuit::newGate() - Invalid logic type!" );
			return ID_NONE;
		}

	} else {
		WARNING( "Circuit::newGate() - Re-used gate ID!" );
		return ID_NONE;
	}
	
	return thisGateID;
}

IDType Circuit::newWire( IDType wireID ) {
	IDType thisWireID;
	WIRE_PTR myWire(new Wire);
	
	if( wireID == ID_NONE ) {
		// If no ID is specified for the new wire, then generate one:
		thisWireID = wireIDCount;
		wireIDCount++;
	} else {
		// Otherwise use the one given and make sure that the ID is not
		// ever re-used for a generated ID:
		thisWireID = wireID;
		wireIDCount = max(wireID + 1, wireIDCount);
	}
	
	// If the wire isn't already created, then make it:
	if( wireList.find(thisWireID) == wireList.end() ) {
		invalidateJunctionGroups();
		wireList[thisWireID] = myWire;
	} else {
		WARNING( "Circuit::newWire() - Re-used wire ID!" );
	}
	
	return thisWireID;
}

IDType Circuit::newJunction( IDType juncID  ) {
	IDType thisJuncID;
	
	if( juncID == ID_NONE ) {
		// If no ID is specified for the new junction, then generate one:
		thisJuncID = juncIDCount;
		juncIDCount++;
	} else {
		// Otherwise use the one given and make sure that the ID is not
		// ever re-used for a generated ID:
		thisJuncID = juncID;
		juncIDCount = max(juncID + 1, juncIDCount);
	}

	JUNC_PTR myJunc(new Junction(thisJuncID) );

	// If the junction isn't already created, then make it:
	if( juncList.find(thisJuncID) == juncList.end() ) {
		juncList[thisJuncID] = myJunc;
	} else {
		WARNING( "Circuit::newJunction() - Re-used junction ID!" );
	}
	
	return thisJuncID;
}

void Circuit::deleteGate( IDType theGate ) {
	if( gateList.find( theGate ) == gateList.end() ) {
		WARNING("Circuit::deleteGate() - Invalid gate ID.");
		return;
	}
	GATE_PTR myGate = gateList[ theGate ];
	
	// Delete the gate's inputs:
	while( myGate->getFirstConnectedInput() != "" ) {
		disconnectGateInput( theGate, myGate->getFirstConnectedInput() );
	}

	// Delete the gate's outputs:
	while( myGate->getFirstConnectedOutput() != "" ) {
		disconnectGateOutput( theGate, myGate->getFirstConnectedOutput() );
	}
	
	// Remove the gate from the circuit:
	// Before it goes, make sure no wire is left naming it. The disconnect loops
	// above ask the GATE which wires it is on, so they only unhook what the gate
	// itself remembers. Any wire that holds a connection the gate has forgotten
	// survives that, and a wire's output list feeds gate ids straight into the
	// next simulation step -- which is the crash this used to produce, arriving
	// somewhere that looked unrelated. Sweep instead of trusting the gate's own
	// bookkeeping: deleting is a user action, not a hot path.
	for( ID_MAP< IDType, WIRE_PTR >::iterator w = wireList.begin(); w != wireList.end(); ++w ) {
		if( w->second == nullptr ) continue;
		if( w->second->forgetGate( theGate ) > 0 ) {
			WARNING("Circuit::deleteGate() - a wire still referenced the gate.");
			wireUpdateList.insert( w->first );   // its state may change now
		}
	}
	gateList.erase( theGate );
	gateUpdateList.erase( theGate );
	if ( polledGates.find( theGate ) != polledGates.end() ) polledGates.erase( theGate );
}

void Circuit::deleteWire( IDType theWire ) {
	if( wireList.find( theWire ) == wireList.end() ) {
		WARNING("Circuit::deleteWire() - Invalid wire ID.");
		return;
	}
	WIRE_PTR myWire = wireList[theWire];
	
	// Delete the wire's inputs:
	// The loop re-reads the wire each time, so it only ends when the callee
	// actually removes the entry. disconnectGateOutput declines to do that when
	// the gate has already gone, which used to spin here forever. Drop the
	// entry ourselves if the call did not.
	WireInput tempI = myWire->getFirstInput();
	while( tempI.gateID != ID_NONE ) {
		disconnectGateOutput( tempI.gateID, tempI.gateOutputID );
		WireInput next = myWire->getFirstInput();
		if( next.gateID == tempI.gateID && next.gateOutputID == tempI.gateOutputID ) {
			WARNING("Circuit::deleteWire() - input would not detach; dropping it.");
			myWire->disconnectInput( tempI.gateID, tempI.gateOutputID );
			next = myWire->getFirstInput();
		}
		tempI = next;
	}

	// Remove the wire from all connected junctions:
	// (This will put all of the connected wires into the update list to have their
	// state updated during the next step.)
	// forgetWire, not disconnectJunction: a wire connected to one junction twice
	// appears once in this deduplicated set, so a single disconnect would leave
	// the junction holding a wire that is about to be destroyed.
	ID_SET< IDType > wireJuncs = myWire->getJunctions();
	ID_SET< IDType >::iterator theJunc = wireJuncs.begin();
	while( theJunc != wireJuncs.end() ) {
		disconnectJunction( *theJunc, theWire );
		if( JUNC_PTR junc = getJunction( *theJunc ) ) junc->forgetWire( theWire );
		theJunc++;
	}

	// Delete the wire's outputs:
	// Same guard as the input loop above.
	WireOutput tempO = myWire->getFirstOutput();
	while( tempO.gateID != ID_NONE ) {
		disconnectGateInput( tempO.gateID, tempO.gateInputID );
		WireOutput next = myWire->getFirstOutput();
		if( next.gateID == tempO.gateID && next.gateInputID == tempO.gateInputID ) {
			WARNING("Circuit::deleteWire() - output would not detach; dropping it.");
			myWire->disconnectOutput( tempO.gateID, tempO.gateInputID );
			next = myWire->getFirstOutput();
		}
		tempO = next;
	}

	// Remove the wire from the update list, since disconnectGateOutput()
	// and disconnectJunction() will add it, and we don't want it
	// updating after it's gone!
	wireUpdateList.erase( theWire );

	// Remove the wire from the circuit:
	invalidateJunctionGroups();
	wireList.erase( theWire );
}

void Circuit::deleteJunction( IDType theJunc ) {
	// During whole-circuit teardown no consumer can observe intermediate nets.
	// Gate destructors still release their junctions, but traversing/scheduling
	// the remaining wires on every removal would make shutdown quadratic.
	if (destroying) { juncList.erase(theJunc); return; }
	if( juncList.find( theJunc ) == juncList.end() ) {
		WARNING("Circuit::deleteJunction() - Invalid junction ID.");
		return;
	}
	JUNC_PTR myJunc = juncList[theJunc];
	invalidateJunctionGroups();
	
	// Unhook all of the junction's connections:
	// (This will put all of the connected wires into the update list to have their
	// state updated during the next step.)
	ID_SET< IDType > juncWires = myJunc->getWires();
	ID_SET< IDType >::iterator theWire = juncWires.begin();
	while( theWire != juncWires.end() ) {
		disconnectJunction( theJunc, *theWire );
		// disconnectJunction only tells the wire to forget this junction when
		// the junction reports the wire fully detached, which it does not for a
		// wire attached twice. The junction is about to be destroyed either way,
		// so make sure no wire is left naming it -- otherwise those wires
		// quietly stop being grouped and the simulation goes wrong with no
		// warning at all.
		if( WIRE_PTR w = getWire( *theWire ) ) w->removeJunction( theJunc );
		theWire++;
	}

	// Take the junction out of the event list, to avoid calling events on it
	// after it has been removed.
	// Empty the priority queue into a temporary stack, filtering out outdated events:
	stack< Event > tempEventStack;
	while( !eventQueue.empty() ) {
		Event tempEvent = eventQueue.top();
		if( !((tempEvent.isJunctionEvent) && (tempEvent.junctionID == theJunc)) ) {
			tempEventStack.push( tempEvent );
		}
		eventQueue.pop();
	}
		
	// Push the stack back into the event queue:
	while( !tempEventStack.empty() ) {
		eventQueue.push( tempEventStack.top() );
		tempEventStack.pop();
	}

	// Remove the junction from the circuit:
	juncList.erase( theJunc );
}

IDType Circuit::connectGateInput( IDType gateID, const string &gateInputID, IDType wireID ) {
	IDType returnWireID = 0;
	
	// First of all, create the wire if it doesn't already exist:
	if( wireList.find(wireID) == wireList.end() ) {
		returnWireID = newWire(wireID);
	}

	// Hook the gate input to the wireID:
	GATE_PTR theGate = getGate( gateID );
	if( theGate == nullptr ) {
		WARNING("Circuit::connectGateInput() - Invalid gate ID.");
		return returnWireID;
	}
	WIRE_PTR theWire = getWire( wireID );
	if( theWire == nullptr ) {
		WARNING("Circuit::connectGateInput() - Wire not found.");
		return returnWireID;
	}
	theGate->connectInput( gateInputID, wireID );
	
	// Hook the wire output to the gateID:
	theWire->connectOutput( gateID, gateInputID );
	
	//TODO: Should trigger some kind of event since the wire now is connected to this here gate,
	// and therefore the gate's input has changed!
			// Gate needs to update its state and pass along events if outputs changed.
			// We basically just need to force it into the update list.
	gateUpdateList.insert( gateID );
	
	return returnWireID;
}

IDType Circuit::connectGateOutput( IDType gateID, const string &gateOutputID, IDType wireID) {
	IDType returnWireID = 0;
	
	// First of all, create the wire if it doesn't already exist:
	if( wireList.find(wireID) == wireList.end() ) {
		returnWireID = newWire(wireID);
	}

	// Connect the wire input to the gate:
	GATE_PTR theGate = getGate( gateID );
	if( theGate == nullptr ) {
		WARNING("Circuit::connectGateOutput() - Invalid gate ID.");
		return returnWireID;
	}
	WIRE_PTR theWire = getWire( wireID );
	if( theWire == nullptr ) {
		WARNING("Circuit::connectGateOutput() - Wire not found.");
		return returnWireID;
	}
	theWire->connectInput( gateID, gateOutputID );

	// Connect the gate output to the wire:
	theGate->connectOutput( gateOutputID, wireID );
	
	
	// Send an event putting the output's value on the wire.
	theGate->resendLastEvent( gateID, gateOutputID, this );
	
	return returnWireID;
}

void Circuit::disconnectGateInput( IDType gateID, const string &gateInputID ) {
	if( gateList.find( gateID ) == gateList.end() ) {
		WARNING("Circuit::disconnectGateInput() - Invalid gate ID.");
		return;
	}
	GATE_PTR myGate = gateList[ gateID ];

	// Disconnect the gate from the wire:
	IDType theWire = myGate->disconnectInput( gateInputID );
	
	// Disconnect the wire from the gate:
	if( wireList.find( theWire ) != wireList.end() ) {
		WIRE_PTR myWire = wireList[ theWire ];
		myWire->disconnectOutput(gateID, gateInputID );
	} else if( theWire != ID_NONE ) {
		WARNING("Circuit::disconnectGateInput() - Wire not found.");
	}

	//TODO: Trigger event to update gate.
			// Gate needs to update its state and pass along events if outputs changed.
			// We basically just need to force it into the update list.
	gateUpdateList.insert( gateID );
}

void Circuit::disconnectGateOutput( IDType gateID, const string &gateOutputID ) {
	if( gateList.find( gateID ) == gateList.end() ) {
		WARNING("Circuit::disconnectGateOutput() - Invalid gate ID.");
		return;
	}
	GATE_PTR myGate = gateList[ gateID ];

	// Wire needs to update based on its other inputs and
	// cause its output gates to update as well. Just force it onto the update list.
	// ADDITION: All wires connected by junctions also need to be updated, and
	// the list needs to be made *before* the wire is disconnected.
	IDType theWire = myGate->getOutputWire( gateOutputID );
	auto oldGroup = cachedJunctionGroup(theWire);
	wireUpdateList.insert(oldGroup->begin(), oldGroup->end());

	// Disconnect the gate from the wire:
	myGate->disconnectOutput( gateOutputID );
	
	// Disconnect the wire from the gate:
	if( wireList.find( theWire ) != wireList.end() ) {
		WIRE_PTR myWire = wireList[ theWire ];
		myWire->disconnectInput(gateID, gateOutputID );
	} else if( theWire != ID_NONE ) {
		WARNING("Circuit::disconnectGateOutput() - Wire not found.");
		return;
	}

	// You also have to clear the event queue of any events scheduled for this
	// gate/gateOutput combination.
	
	// Empty the priority queue into a temporary stack, filtering out outdated events:
	stack< Event > tempEventStack;
	while( !eventQueue.empty() ) {
		Event tempEvent = eventQueue.top();
		if( !((!tempEvent.isJunctionEvent) && (tempEvent.gateID == gateID) && (tempEvent.gateOutputID == gateOutputID)) ) {
			tempEventStack.push( tempEvent );
		}
		eventQueue.pop();
	}
	
	// Push the stack back into the event queue:
	while( !tempEventStack.empty() ) {
		eventQueue.push( tempEventStack.top() );
		tempEventStack.pop();
	}

	return;
}

void Circuit::connectJunction( IDType juncID, IDType wireID ) {
//TODO: Warn the user when a junction cannot happen!
	if( juncList.find( juncID ) == juncList.end() ) return;
	if( wireList.find( wireID ) == wireList.end() ) return;


	// Get the junction and wire:
	JUNC_PTR myJunc = juncList[juncID];
	WIRE_PTR myWire = wireList[wireID];
	
	// Link the wire to the junction.
	myJunc->connectWire( wireID );

	// Connect the wire to the junction:
	myWire->addJunction( juncID );
	invalidateJunctionGroups();
	if (topologyEditDepth) { topologyDirtySeeds.insert(wireID); return; }

	// Put all the wires of the junction group into the update list to have its
	// state updated during the next step.
	// (Note: Do this before after hooking up the wire!)
	ID_SET< IDType > juncWires = getJunctionGroupIDs( wireID );
	wireUpdateList.insert( juncWires.begin(), juncWires.end() );
}

void Circuit::disconnectJunction( IDType juncID, IDType wireID ) {
//TODO: Warn the user when a junction cannot happen!
	if( juncList.find( juncID ) == juncList.end() ) return;
	if( wireList.find( wireID ) == wireList.end() ) return;

	// Put all the wires of the junction group into the update list to have its
	// state updated during the next step.
	// (Note: Do this before unhooking the wire!)
	auto oldGroup = cachedJunctionGroup(wireID);
	wireUpdateList.insert(oldGroup->begin(), oldGroup->end());

	// Get the junction and wire:
	JUNC_PTR myJunc = juncList[juncID];
	WIRE_PTR myWire = wireList[wireID];
	
	// Unlink the wire from the junction.
	if( myJunc->disconnectWire( wireID ) ) {
		// If the junction has no more of this wire
		// connected to it, then unhook the wire from the junction:
		myWire->removeJunction( juncID );
	}
	invalidateJunctionGroups();
}

void Circuit::createEvent( TimeType eventTime, IDType wireID, IDType gateID, const string &gateOutputID, StateType newState ) {
	Event myEvent;
	myEvent.eventTime = eventTime;
	myEvent.wireID = wireID;
	myEvent.gateID = gateID;
	myEvent.gateOutputID = gateOutputID;
	myEvent.newState = newState;

	ostringstream oss;
	oss << "Creating event for gate " << gateID << " output " << gateOutputID << " to state " << (int) newState << " at time = " << eventTime << "." << endl;
	WARNING(oss.str());

	// Push the event onto the event queue:
	eventQueue.push(myEvent);
}

TimeType Circuit::createDelayedEvent( TimeType delay, IDType wireID, IDType gateID, const string &gateOutputID, StateType newState ) {
	if( (wireID != ID_NONE) && (gateOutputID != "") ) {
		createEvent( delay + getSystemTime(), wireID, gateID, gateOutputID, newState );
	}
	return delay + getSystemTime();
}

void Circuit::createJunctionEvent( TimeType eventTime, IDType juncID, bool newState ) {
	Event myEvent;
	myEvent.eventTime = eventTime;
	myEvent.isJunctionEvent = true;
	myEvent.newJunctionState = newState;
	myEvent.junctionID = juncID;

	// Push the event onto the event queue:
	eventQueue.push(myEvent);
}

void Circuit::destroyAllEvents( void ) {

	while( !eventQueue.empty() ) {
		eventQueue.pop();
	}

	gateUpdateList.clear();
	wireUpdateList.clear();
}

void Circuit::setGateParameter( IDType gateID, const string &paramName, const string &value ) {
	if( gateList.find( gateID ) != gateList.end() ) {
		if( gateList[gateID]->setParameter( paramName, value ) ) {
			// If the gate has changed parameters and needs updated, then
			// add it to the gateUpdateList:
			gateUpdateList.insert( gateID );
		}
	} else {
		WARNING("Circuit::setGateParameter() - Gate not found.");
	}
	return;
}

void Circuit::setGateInputParameter( IDType gateID, const string & inputID, const string & paramName, const string & value ) {
	if( gateList.find( gateID ) != gateList.end() ) {
		if( gateList[gateID]->setInputParameter( inputID, paramName, value ) ) {
			// If the gate has changed parameters and needs updated, then
			// add it to the gateUpdateList:
			gateUpdateList.insert( gateID );
		}
	} else {
		WARNING("Circuit::setGateParameter() - Gate not found.");
	}
	return;
}

void Circuit::setGateOutputParameter( IDType gateID, const string & outputID, const string & paramName, const string & value ) {
	if( gateList.find( gateID ) != gateList.end() ) {
		if( gateList[gateID]->setOutputParameter( outputID, paramName, value ) ) {
			// If the gate has changed parameters and needs updated, then
			// add it to the gateUpdateList:
			gateUpdateList.insert( gateID );
		}
	} else {
		WARNING("Circuit::setGateParameter() - Gate not found.");
	}
	return;
}

void Circuit::addUpdateParam(IDType gateID, const string & paramName) {
	paramUpdateList.push_back(changedParam(gateID, paramName));
};

vector < changedParam > Circuit::getParamUpdateList() {
	return paramUpdateList;
};

void Circuit::clearParamUpdateList() {
	paramUpdateList.clear();
};

ID_SET< IDType > Circuit::getGateIDs() {
	ID_SET< IDType > idList;
	ID_MAP< IDType, GATE_PTR >::iterator thisGate = gateList.begin();
	while (thisGate != gateList.end()) {
		idList.insert(thisGate->first);
		thisGate++;
	}
	return idList;
};


// ************ Circuit inspection methods **************

string Circuit::getGateParameter( IDType gateID, const string & paramName ) {

	if( gateList.find( gateID ) != gateList.end() ) {
		return gateList[ gateID ]->getParameter( paramName );
	} else {
		WARNING("Circuit::setGateParameter() - Gate not found.");
	}
	return "";
}

StateType Circuit::getWireState( IDType wireID ) {
	if( wireList.find( wireID ) != wireList.end() ) {
		return wireList[wireID]->getState();
	} else {
		WARNING("Circuit::getWireState() - Wire does not exist.");
		return UNKNOWN;
	}
}

void Circuit::setJunctionState( IDType juncID, bool newState ) {
//TODO: Warn the user when a junction doesn't exist!
	if( juncList.find( juncID ) == juncList.end() ) return;

	// Get the junction:
	JUNC_PTR myJunc = juncList[juncID];
	if (myJunc->getEnableState() != newState) invalidateJunctionGroups();
	myJunc->setEnableState( newState );
	if (topologyEditDepth) {
		auto wires = myJunc->getWires();
		topologyDirtySeeds.insert(wires.begin(), wires.end());
		return;
	}

	// Put all of the connected wires into the "wireUpdateList" list to have their
	// state updated during the next (or current) step() call.
	//NOTE: MUST add ALL wires in ALL junction nodes that are attached to this junction!
	ID_SET< IDType > juncWires = myJunc->getWires();
	ID_SET<IDType> done;
	for (auto wire : juncWires) {
		if (done.count(wire)) continue;
		auto group = cachedJunctionGroup(wire);
		wireUpdateList.insert(group->begin(), group->end());
		done.insert(group->begin(), group->end());
	}
}

bool Circuit::getJunctionState( IDType juncID ) {
//TODO: Warn the user when a junction doesn't exist!
	if( juncList.find( juncID ) == juncList.end() ) return false;

	// Get the junction:
	JUNC_PTR myJunc = juncList[juncID];
	return myJunc->getEnableState();
}

TimeType Circuit::getSystemTime( void ) {
	return systemTime;
}

set< IDType > Circuit::getJunctionGroupIDs( IDType wireID ) {
	return *cachedJunctionGroup(wireID);
}

void Circuit::invalidateJunctionGroups() {
	junctionGroupCache.clear();
}

void Circuit::flushTopologyEdits() {
	if (topologyEditDepth || topologyDirtySeeds.empty()) return;
	std::set<IDType> done;
	for (auto seed : topologyDirtySeeds) {
		if (done.count(seed)) continue;
		auto group = cachedJunctionGroup(seed);
		wireUpdateList.insert(group->begin(), group->end());
		done.insert(group->begin(), group->end());
	}
	topologyDirtySeeds.clear();
}

Circuit::JunctionGroup Circuit::cachedJunctionGroup(IDType wireID) {
	auto cached = junctionGroupCache.find(wireID);
	if (cached != junctionGroupCache.end()) return cached->second;
	auto members = std::make_shared<std::set<IDType>>();
	if (!getWire(wireID)) return members;
	members->insert(wireID);
	std::vector<IDType> frontier(1, wireID);
	std::set<IDType> visitedJunctions;
	for (size_t i=0; i<frontier.size(); ++i) {
		auto wire = getWire(frontier[i]);
		if (!wire) continue;
		for (auto junctionID : wire->getJunctions()) {
			if (!visitedJunctions.insert(junctionID).second) continue;
			auto junction = getJunction(junctionID);
			if (!junction || !junction->getEnableState()) continue;
			for (auto neighbor : junction->getWires()) {
				if (getWire(neighbor) && members->insert(neighbor).second)
					frontier.push_back(neighbor);
			}
		}
	}
	for (auto member : *members) junctionGroupCache[member] = members;
	return members;
}

set< WIRE_PTR > Circuit::getJunctionGroup( IDType wireID ) {
	// This is the wire group that will be returned:
	set< WIRE_PTR > wireGroup;

	// Get the IDs of connected wires:
	set< IDType > wireGroupIDs = getJunctionGroupIDs( wireID );

	// Convert all of the wire IDs into wire pointers:
	set< IDType >::iterator wireIDs = wireGroupIDs.begin();
	while( wireIDs != wireGroupIDs.end() ) {
		IDType theWireID = *wireIDs;
		WIRE_PTR theWirePtr = wireList[ theWireID ];
		wireGroup.insert( theWirePtr );
		wireIDs++;
	}

	return wireGroup;
}

set< WIRE_PTR > Circuit::getJunctionGroup( set< IDType >* wireGroupIDs ) {
	// This is the wire group that will be returned:
	set< WIRE_PTR > wireGroup;

	// Convert all of the wire IDs into wire pointers:
	set< IDType >::iterator wireIDs = wireGroupIDs->begin();
	while( wireIDs != wireGroupIDs->end() ) {
		IDType theWireID = *wireIDs;
		WIRE_PTR theWirePtr = wireList[ theWireID ];
		wireGroup.insert( theWirePtr );
		wireIDs++;
	}

	return wireGroup;
}

ID_MAP< string, IDType >* Circuit::getJunctionIDs() {
	return &junctionIDs;
}

ID_MAP< string, unsigned long >* Circuit::getJunctionUseCounter() {
	return &junctionUseCounter;
}

GATE_PTR Circuit::getGate(IDType theGate) const {
	ID_MAP< IDType, GATE_PTR >::const_iterator it = gateList.find(theGate);
	return it != gateList.end() ? it->second : GATE_PTR();
}

WIRE_PTR Circuit::getWire(IDType theWire) const {
	ID_MAP< IDType, WIRE_PTR >::const_iterator it = wireList.find(theWire);
	return it != wireList.end() ? it->second : WIRE_PTR();
}

JUNC_PTR Circuit::getJunction(IDType theJunc) const {
	ID_MAP< IDType, JUNC_PTR >::const_iterator it = juncList.find(theJunc);
	return it != juncList.end() ? it->second : JUNC_PTR();
}

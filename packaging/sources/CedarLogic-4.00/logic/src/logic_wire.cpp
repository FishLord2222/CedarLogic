/*****************************************************************************
   Project: CEDAR Logic Simulator
   Copyright 2006 Cedarville University, Benjamin Sprague,
                     Matt Lewellyn, and David Knierim
   All rights reserved.
   For license information see license.txt included with distribution.   
*****************************************************************************/

// logic_wire.cpp: implementation of the Wire class.
//
//////////////////////////////////////////////////////////////////////

#include <iostream>
#include "logic_wire.h"
#include "logic_defaults.h"
#include "logic_circuit.h"
#include "logic_junction.h"


// Definition of operator for WireInput (Allows it to be stored in maps).
bool operator < (const WireInput &left, const WireInput &right) {
	return left.gateID < right.gateID || (left.gateID == right.gateID && left.gateOutputID < right.gateOutputID);
}


// Definition of operator for WireOutput (Allows it to be stored in maps).
bool operator < (const WireOutput &left, const WireOutput &right) {
	return left.gateID < right.gateID || (left.gateID == right.gateID && left.gateInputID < right.gateInputID);
}


// Definition of operator for WIRE_PTR (Allows it to be stored in sets).
bool operator < (const WIRE_PTR &left, const WIRE_PTR &right) {
	return ( left.get() < right.get() );
}


//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

Wire::~Wire()
{

}


// Change the state of one of the wires' inputs. Don't update the internal state yet.
void Wire::setInputState(IDType gateID, string gateOutputID, StateType newState)
{
	WireInput theInput( gateID, gateOutputID, newState );
	if( inputList.find( theInput ) == inputList.end() ) {
		WARNING("Wire::setInputState() - Invalid input ID.");
	} else {
		// Set the new state of the WireInput:
		// (Erase the old one, and re-create the new one.)
		inputList.erase( inputList.find( theInput ) );
		inputList.insert( theInput );
	}
}


// Update the internal state of the wire.
// Return the new state.
StateType Wire::calculateState(set<WIRE_PTR> wireGroup) {
    wireState = resolveState(std::vector<WIRE_PTR>(wireGroup.begin(), wireGroup.end()));
    return wireState;
}

StateType Wire::resolveState(const std::vector<WIRE_PTR> &wireGroup) {
    bool states[NUM_STATES] = {};
    for (const auto &wire : wireGroup) {
        if (wire->inputList.empty()) states[HI_Z] = true;
        for (const auto &input : wire->inputList) states[input.inputState] = true;
    }
    if ((states[ZERO] && states[ONE]) || states[CONFLICT]) return CONFLICT;
    if (states[ONE]) return ONE;
    if (states[ZERO]) return ZERO;
    if (states[UNKNOWN]) return UNKNOWN;
    if (states[HI_Z]) return HI_Z;
    return UNKNOWN;
}

// Force the wire to change state (used when a wire is in a junction group):
void Wire::forceState(StateType newState) {
	wireState = newState;
}


// Returns a list of output gates that this wire affects.
std::vector<IDType> Wire::getOutputGates()
{
	std::vector<IDType> outputGates;
	auto thisGate = outputList.begin();

	while (thisGate != outputList.end()) {
		outputGates.push_back(thisGate->gateID);
		thisGate++;
	}

	return outputGates;
}


// Return the current state of the wire:
StateType Wire::getState() const
{
	return wireState;
}

	
// Connect a gate output to this wire:
void Wire::connectInput( IDType gateID, string gateOutputID )
{
	// Only one wire input per gate & gateOutput is allowed.
	// (The input's state is initialized to "unknown".)
	WireInput newInput( gateID, gateOutputID, UNKNOWN );
	
	// Add it into the input list:
	inputList.insert( newInput );
}


// Disconnect a gate output from this wire's input.
void Wire::disconnectInput( IDType gateID, string gateOutputID ) {

	// Verify that the input exists:
	if( inputList.find( WireInput( gateID, gateOutputID ) ) == inputList.end() ) {
		WARNING("Wire::disconnectInput() - Input does not exist.");
		return;
	}

	// Remove that input from the wire's list:
	inputList.erase( WireInput( gateID, gateOutputID ) );
}


// Connect this wire to a gate input:
void Wire::connectOutput( IDType gateID, string gateInputID )
{
	// When adding multiple output gates, we should create a list of outputs with no duplicates.
	// A particular gate/inputID combination should only show up once in the outputGateList.
	
	// Store the gateIDs and the gateInputIDs in the gate lists:
	this->outputList.insert( WireOutput( gateID, gateInputID ) );
}


// Disconnect a gate input from this wire's output:
void Wire::disconnectOutput( IDType gateID, string gateInputID ) {
	// Verify that the output exists:
	if( outputList.find( WireOutput( gateID, gateInputID ) ) == outputList.end() ) {
		WARNING("Wire::disconnectOutput() - Output does not exist.");
		return;
	}

	// Remove that output from the wire's list:
	outputList.erase( WireOutput( gateID, gateInputID ) );
}

// Every trace of a gate, whichever pin it sat on. Used when the gate is going
// away for good and the wire must not be left naming it.
size_t Wire::forgetGate( IDType gateID ) {
	size_t removed = 0;
	for( ID_SET< WireInput >::iterator i = inputList.begin(); i != inputList.end(); ) {
		if( i->gateID == gateID ) { inputList.erase( i++ ); removed++; }
		else { ++i; }
	}
	for( ID_SET< WireOutput >::iterator o = outputList.begin(); o != outputList.end(); ) {
		if( o->gateID == gateID ) { outputList.erase( o++ ); removed++; }
		else { ++o; }
	}
	return removed;
}


// Get the first non-external input of the wire:
// If there are no non-external inputs, then it returns a WireInput with gateID == ID_NONE;
WireInput Wire::getFirstInput() {
	auto inP = inputList.begin();

	while (inP != inputList.end()) {
		WireInput temp = *inP;
		if (temp.gateID != ID_NONE) {
			return temp;
		}
		inP++;
	}

	WireInput junk(ID_NONE, "");
	return junk;
}


// Get the first output of the wire:
// If there are no outputs, then it returns a WireOutput with gateID == ID_NONE;
WireOutput Wire::getFirstOutput() {
	if (outputList.empty()) {
		WireOutput junk(ID_NONE, "");
		return junk;
	}

	return *(outputList.begin());
}



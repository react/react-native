/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

'use strict';

const React = require('react');
const {StyleSheet, Text, TouchableOpacity, View} = require('react-native');

const filters = ['Basic', 'UI', 'ListView', 'iOS', 'Android'];

type Props = {
  onFilterButtonPress: (filter: string) => unknown, //optional only for testing
  currentFilter?: string,
  ...
};

class RNTesterListFilters extends React.Component<
  Props,
  {currentFilter: string},
> {
  constructor(props: Props) {
    super(props);
    this.state = {
      currentFilter: '',
    };
  }

  _getCurrentFilter(): string {
    return this.props.currentFilter ?? this.state.currentFilter;
  }

  filterPressed: any = filterLabel => {
    const newFilter =
      this._getCurrentFilter() === filterLabel ? '' : filterLabel;
    if (this.props.currentFilter === undefined) {
      this.setState({
        currentFilter: newFilter,
      });
    }
    this.props.onFilterButtonPress(newFilter);
  };

  render(): React.Node {
    const currentFilter = this._getCurrentFilter();
    return (
      <View style={styles.container}>
        {filters.map(filterLabel => {
          return (
            <TouchableOpacity
              key={filterLabel}
              style={[
                styles.pillStyle,
                {
                  backgroundColor:
                    currentFilter === filterLabel ? '#045cfc' : 'white',
                },
              ]}
              onPress={() => this.filterPressed(filterLabel)}>
              <Text
                style={{
                  color: currentFilter === filterLabel ? 'white' : '#045cfc',
                }}>
                {filterLabel}
              </Text>
            </TouchableOpacity>
          );
        })}
      </View>
    );
  }
}

const styles = StyleSheet.create({
  container: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'center',
  },
  pillStyle: {
    padding: 10,
    marginHorizontal: 5,
    marginVertical: 10,
    borderRadius: 20,
    borderWidth: 1,
    borderColor: '#045cfc',
  },
});

module.exports = RNTesterListFilters;

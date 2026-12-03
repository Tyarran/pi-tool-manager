class Text {
  constructor(text) {
    this.text = text;
  }
}

class Container {
  constructor() {
    this.children = [];
  }

  addChild(component) {
    this.children.push(component);
  }
}

module.exports = { Text, Container };
